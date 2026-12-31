#include "kanti_lib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
  #include <fcntl.h>
  #include <io.h>
  #include <windows.h>
  #include <shellapi.h>
/* The words of the command line as UTF-8, whatever the code page of the console is. */
static char **utf8_args(int *argc, char **argv) {
    int n = 0;
    wchar_t **w = CommandLineToArgvW(GetCommandLineW(), &n);
    char **out = w ? (char **)calloc((size_t)n + 1, sizeof *out) : NULL;
    if (!out) return argv;
    for (int i = 0; i < n; i++) {
        int len = WideCharToMultiByte(CP_UTF8, 0, w[i], -1, NULL, 0, NULL, NULL);
        out[i] = (char *)malloc((size_t)(len > 0 ? len : 1));
        if (!out[i]) return argv;
        if (len > 0) WideCharToMultiByte(CP_UTF8, 0, w[i], -1, out[i], len, NULL, NULL);
        else out[i][0] = 0;
    }
    LocalFree(w);
    *argc = n;
    return out;
}
#endif

static int checksum_cb(const int16_t *pcm, int n, void *user) {
    uint32_t *sum = (uint32_t *)user;
    for (int i = 0; i < n; i++) {
        uint16_t v = (uint16_t)pcm[i];
        *sum = (*sum ^ (v & 255u)) * 16777619u;
        *sum = (*sum ^ (v >> 8)) * 16777619u;
    }
    return 0;
}

static int check_lines(const char *path, uint32_t seed) {
    FILE *in = fopen(path, "r");
    if (!in) { perror(path); return 1; }
    char line[4096];
    for (int i = 1; fgets(line, sizeof line, in); i++) {
        line[strcspn(line, "\r\n")] = 0;
        uint32_t sum = 2166136261u;
        int samples = kanti_stream(line, seed, checksum_cb, &sum);
        if (samples <= 0) {
            fprintf(stderr, "Line %d could not be spoken (err %d)\n", i, samples);
            fclose(in);
            return 1;
        }
        printf("%d %d %u\n", i, samples, (unsigned)sum);
    }
    int failed = ferror(in);
    if (fclose(in) || failed) { perror(path); return 1; }
    return 0;
}

static char *read_stdin_all(void) {
    size_t cap = 4096, len = 0;
    char *buf = (char *)malloc(cap);
    if (!buf) return NULL;
    for (;;) {
        if (len + 1024 > cap) {
            cap *= 2;
            char *next = (char *)realloc(buf, cap);
            if (!next) { free(buf); return NULL; }
            buf = next;
        }
        size_t n = fread(buf + len, 1, cap - len - 1, stdin);
        len += n;
        if (n == 0) break;
    }
    buf[len] = '\0';
    return buf;
}

int main(int argc, char **argv) {
#if defined(_WIN32)
    argv = utf8_args(&argc, argv);
#endif
    uint32_t seed = KANTI_DEFAULT_SEED;
    const char *out_path = NULL;
    const char *lines_path = NULL;
    const char *text_arg = NULL;
    int from_stdin = 0;
    int to_stdout = 0;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--lines") && i + 1 < argc) {
            lines_path = argv[++i];
        } else if ((!strcmp(argv[i], "-o") || !strcmp(argv[i], "--out")) && i + 1 < argc) {
            out_path = argv[++i];
        } else if (!strcmp(argv[i], "--seed") && i + 1 < argc) {
            seed = (uint32_t)strtoul(argv[++i], NULL, 0);
        } else if (!strcmp(argv[i], "--stdin")) {
            from_stdin = 1;
        } else if (!strcmp(argv[i], "--stdout")) {
            to_stdout = 1;
        } else if (!text_arg) {
            text_arg = argv[i];
        } else if (!out_path) {
            out_path = argv[i];
        }
    }

    if (lines_path) {
        return check_lines(lines_path, seed);
    }

    char *stdin_text = NULL;
    if (from_stdin) {
        stdin_text = read_stdin_all();
        text_arg = stdin_text;
    }

    if (!text_arg || (!out_path && !to_stdout)) {
        fprintf(stderr, "usage: kanti-tts \"Text.\" out.wav [--seed 0x5EED1234]\n"
                        "       kanti-tts --stdin -o out.wav\n"
                        "       kanti-tts \"Text.\" --stdout\n"
                        "       kanti-tts --lines FILE\n");
        free(stdin_text);
        return 2;
    }

    if (to_stdout) {
#if defined(_WIN32)
        _setmode(_fileno(stdout), _O_BINARY);
#endif
        uint8_t *wav = NULL;
        int wav_len = kanti_say_wav(text_arg, seed, &wav);
        free(stdin_text);
        if (wav_len <= 0) {
            fprintf(stderr, "kanti-tts: synthesis error (%d)\n", wav_len);
            return wav_len == KANTI_ERR_EMPTY ? 3 : 1;
        }
        size_t wrote = fwrite(wav, 1, (size_t)wav_len, stdout);
        kanti_free(wav);
        return wrote == (size_t)wav_len ? 0 : 1;
    }

    int samples = kanti_say_wav_file(text_arg, seed, out_path);
    free(stdin_text);
    if (samples <= 0) {
        fprintf(stderr, "kanti-tts: synthesis error (%d)\n", samples);
        return samples == KANTI_ERR_EMPTY ? 3 : 1;
    }
    return 0;
}
