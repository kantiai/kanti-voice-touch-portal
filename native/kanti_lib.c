#include "kanti_lib.h"
#include "kt.h"
#include "g2p.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
  #include <windows.h>
  static INIT_ONCE g_lock_once = INIT_ONCE_STATIC_INIT;
  static CRITICAL_SECTION g_lock;
  static BOOL CALLBACK init_lock_cb(PINIT_ONCE once, PVOID param, PVOID *ctx) {
      (void)once; (void)param; (void)ctx;
      InitializeCriticalSection(&g_lock);
      return TRUE;
  }
  static void kanti_lock(void) {
      InitOnceExecuteOnce(&g_lock_once, init_lock_cb, NULL, NULL);
      EnterCriticalSection(&g_lock);
  }
  static void kanti_unlock(void) { LeaveCriticalSection(&g_lock); }
#else
  #include <pthread.h>
  static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
  static void kanti_lock(void) { pthread_mutex_lock(&g_lock); }
  static void kanti_unlock(void) { pthread_mutex_unlock(&g_lock); }
#endif

/* Paths are UTF-8 on every system. Windows needs them as wide text, or a folder named "Jürgen" fails. */
#if defined(_WIN32)
  static wchar_t *wide(const char *s) {
      int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, NULL, 0);
      UINT cp = CP_UTF8;
      if (n <= 0) { cp = CP_ACP; n = MultiByteToWideChar(cp, 0, s, -1, NULL, 0); } /* old ANSI callers */
      wchar_t *w = n > 0 ? (wchar_t *)malloc((size_t)n * sizeof *w) : NULL;
      if (w) MultiByteToWideChar(cp, 0, s, -1, w, n);
      return w;
  }
  static FILE *open_write(const char *path) {
      wchar_t *w = wide(path);
      FILE *f = w ? _wfopen(w, L"wb") : NULL;
      free(w);
      return f;
  }
  static void delete_file(const char *path) {
      wchar_t *w = wide(path);
      if (w) DeleteFileW(w);
      free(w);
  }
  static int swap_in(const char *from, const char *to) {
      wchar_t *a = wide(from), *b = wide(to);
      int ok = a && b && MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING);
      free(a);
      free(b);
      return ok;
  }
#else
  static FILE *open_write(const char *path) { return fopen(path, "wb"); }
  static void delete_file(const char *path) { remove(path); }
  static int swap_in(const char *from, const char *to) { return rename(from, to) == 0; }
#endif

static int g_ready = 0;

static void ensure_init_locked(void) {
    if (!g_ready) {
        kt_init();
        g_ready = 1;
    }
}

static int is_blank_text(const char *s) {
    if (!s) return 1;
    for (; *s; s++) {
        if ((unsigned char)*s > ' ') return 0;
    }
    return 1;
}

static size_t split_boundary(const char *s, size_t end) {
    size_t space = 0;
    for (size_t i = end; i > end / 2; --i) {
        if ((unsigned char)s[i] <= ' ') {
            if (s[i - 1] == '.' || s[i - 1] == '?' || s[i - 1] == '!') return i;
            if (!space) space = i;
        }
    }
    if (space) return space;
    while (end && ((unsigned char)s[end] & 0xC0u) == 0x80u) --end;
    return end;
}

typedef struct {
    kanti_pcm_cb cb;
    void *user;
    int aborted;
    int total;
} stream_ctx;

static void stream_sink(const int16_t *pcm, int n, void *user) {
    stream_ctx *ctx = (stream_ctx *)user;
    if (ctx->aborted) return;
    ctx->total += n;
    if (ctx->cb && ctx->cb(pcm, n, ctx->user) != 0) {
        ctx->aborted = 1;
    }
}

KANTI_API void kanti_init(void) {
    kanti_lock();
    ensure_init_locked();
    kanti_unlock();
}

KANTI_API int kanti_sample_rate(void) { return KANTI_SAMPLE_RATE; }
KANTI_API uint32_t kanti_default_seed(void) { return KANTI_DEFAULT_SEED; }

KANTI_API int kanti_stream(const char *text, uint32_t seed, kanti_pcm_cb cb, void *user) {
    if (is_blank_text(text)) return KANTI_ERR_EMPTY;

    kanti_lock();
    ensure_init_locked();

    stream_ctx ctx;
    ctx.cb = cb;
    ctx.user = user;
    ctx.aborted = 0;
    ctx.total = 0;

    const char *s = text;
    size_t left = strlen(s);
    char piece[4096 + 16];
    uint8_t ids[1040];
    int spoken = 0;

    while (left > 0 && !ctx.aborted) {
        size_t n = left > 4096 ? split_boundary(s, 4096) : left;
        int count;
        for (;;) {
            if (!n) { kanti_unlock(); return KANTI_ERR_SYNTH; }
            memcpy(piece, s, n);
            memset(piece + n, 0, 16);
            count = esp_g2p_text_to_ids(piece, ids, sizeof ids, NULL);
            if (count < 1024) break;
            n = split_boundary(s, n / 2);
        }
        if (count >= 3) {
            int got = kt_say(piece, seed, stream_sink, &ctx);
            if (got <= 0) { kanti_unlock(); return KANTI_ERR_SYNTH; }
            spoken = 1;
        }
        s += n;
        left -= n;
    }

    int res = spoken ? ctx.total : KANTI_ERR_SYNTH;
    kanti_unlock();
    return res;
}

typedef struct {
    int16_t *data;
    size_t len;
    size_t cap;
    int oom;
} pcm_buf;

static int pcm_collect(const int16_t *pcm, int n, void *user) {
    pcm_buf *b = (pcm_buf *)user;
    if (b->oom) return 1;
    if (b->len + (size_t)n > b->cap) {
        size_t new_cap = b->cap ? b->cap * 2 : 32768;
        while (new_cap < b->len + (size_t)n) new_cap *= 2;
        int16_t *next = (int16_t *)realloc(b->data, new_cap * sizeof(int16_t));
        if (!next) {
            b->oom = 1;
            return 1;
        }
        b->data = next;
        b->cap = new_cap;
    }
    memcpy(b->data + b->len, pcm, (size_t)n * sizeof(int16_t));
    b->len += (size_t)n;
    return 0;
}

KANTI_API int kanti_say_pcm(const char *text, uint32_t seed, int16_t **out_pcm) {
    if (!out_pcm) return KANTI_ERR_SYNTH;
    *out_pcm = NULL;
    if (is_blank_text(text)) return KANTI_ERR_EMPTY;

    pcm_buf b = { NULL, 0, 0, 0 };
    int rc = kanti_stream(text, seed, pcm_collect, &b);
    if (b.oom) {
        free(b.data);
        return KANTI_ERR_ALLOC;
    }
    if (rc <= 0) {
        free(b.data);
        return rc;
    }
    *out_pcm = b.data;
    return (int)b.len;
}

static void put_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void put_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void fill_wav_header(uint8_t hdr[44], uint32_t data_bytes) {
    memcpy(hdr + 0, "RIFF", 4);
    put_le32(hdr + 4, 36u + data_bytes);
    memcpy(hdr + 8, "WAVEfmt ", 8);
    put_le32(hdr + 16, 16u);
    put_le16(hdr + 20, 1u);
    put_le16(hdr + 22, 1u);
    put_le32(hdr + 24, (uint32_t)KANTI_SAMPLE_RATE);
    put_le32(hdr + 28, (uint32_t)(KANTI_SAMPLE_RATE * 2));
    put_le16(hdr + 32, 2u);
    put_le16(hdr + 34, 16u);
    memcpy(hdr + 36, "data", 4);
    put_le32(hdr + 40, data_bytes);
}

KANTI_API int kanti_say_wav(const char *text, uint32_t seed, uint8_t **out_wav) {
    if (!out_wav) return KANTI_ERR_SYNTH;
    *out_wav = NULL;
    int16_t *pcm = NULL;
    int samples = kanti_say_pcm(text, seed, &pcm);
    if (samples <= 0) return samples;

    uint32_t data_bytes = (uint32_t)samples * 2u;
    uint8_t *wav = (uint8_t *)malloc(44u + data_bytes);
    if (!wav) {
        free(pcm);
        return KANTI_ERR_ALLOC;
    }
    fill_wav_header(wav, data_bytes);
    for (int i = 0; i < samples; i++) {
        put_le16(wav + 44 + (size_t)i * 2, (uint16_t)pcm[i]);
    }
    free(pcm);
    *out_wav = wav;
    return (int)(44u + data_bytes);
}

KANTI_API int kanti_say_wav_file(const char *text, uint32_t seed, const char *path) {
    if (!path || !path[0]) return KANTI_ERR_IO;
    uint8_t *wav = NULL;
    int wav_len = kanti_say_wav(text, seed, &wav);
    if (wav_len <= 0) return wav_len;

    char part[4096];
    int plen = snprintf(part, sizeof part, "%s.part", path);
    if (plen < 0 || (size_t)plen >= sizeof part) {
        free(wav);
        return KANTI_ERR_IO;
    }
    FILE *f = open_write(part);
    if (!f) {
        free(wav);
        return KANTI_ERR_IO;
    }
    size_t wrote = fwrite(wav, 1, (size_t)wav_len, f);
    int failed = ferror(f) || wrote != (size_t)wav_len;
    if (fclose(f) || failed || !swap_in(part, path)) {
        delete_file(part);
        free(wav);
        return KANTI_ERR_IO;
    }
    free(wav);
    return (wav_len - 44) / 2;
}

KANTI_API void kanti_free(void *ptr) {
    free(ptr);
}
