#ifndef KANTI_LIB_H
#define KANTI_LIB_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
  #if defined(KANTI_BUILD_DLL)
    #define KANTI_API __declspec(dllexport)
  #elif defined(KANTI_STATIC)
    #define KANTI_API
  #else
    #define KANTI_API __declspec(dllimport)
  #endif
#else
  #define KANTI_API __attribute__((visibility("default")))
#endif

#define KANTI_SAMPLE_RATE 24000
#define KANTI_DEFAULT_SEED 0x5EED1234u

#define KANTI_OK 0
#define KANTI_ERR_SYNTH -1
#define KANTI_ERR_EMPTY -2
#define KANTI_ERR_ALLOC -3
#define KANTI_ERR_IO -4

typedef int (*kanti_pcm_cb)(const int16_t *pcm, int n, void *user);

KANTI_API void kanti_init(void);
KANTI_API int kanti_sample_rate(void);
KANTI_API uint32_t kanti_default_seed(void);

/* Stream PCM chunks (up to 192 int16 samples per callback).
 * Return non-zero from cb to abort early.
 * Returns total samples emitted (>0) or negative KANTI_ERR_*. */
KANTI_API int kanti_stream(const char *text, uint32_t seed, kanti_pcm_cb cb, void *user);

/* Synthesize full PCM buffer (allocated with malloc; caller frees with kanti_free).
 * Returns sample count (>0) or negative KANTI_ERR_*. */
KANTI_API int kanti_say_pcm(const char *text, uint32_t seed, int16_t **out_pcm);

/* Synthesize full 24 kHz mono 16-bit WAV buffer (caller frees with kanti_free).
 * Returns byte count (>44) or negative KANTI_ERR_*. */
KANTI_API int kanti_say_wav(const char *text, uint32_t seed, uint8_t **out_wav);

/* Synthesize directly to a WAV file on disk atomically.
 * Returns sample count (>0) or negative KANTI_ERR_*. */
KANTI_API int kanti_say_wav_file(const char *text, uint32_t seed, const char *path);

KANTI_API void kanti_free(void *ptr);

#ifdef __cplusplus
}
#endif

#endif
