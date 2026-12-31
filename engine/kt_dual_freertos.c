/* Two-core hooks for ESP-IDF (FreeRTOS): the sound half of each 64 ms tile runs in a task on core 1 while kt_say works on core 0.
 * Not yet run on a real board. The same hand-over was tested on both CPUs of the simulated ESP32-S3 and with threads on a Mac.
 * Call kt_dual_start() once, then kt_init() (about 150 million instructions, once), then kt_say() from a task pinned to core 0. */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "kt.h"
static SemaphoreHandle_t go, done; static void (*volatile job)(void *); static void *volatile arg;
static void worker(void *u) { (void)u; for (;;) { xSemaphoreTake(go, portMAX_DELAY); job(arg); xSemaphoreGive(done); } }
void kt_dual_start(void) { go = xSemaphoreCreateBinary(); done = xSemaphoreCreateBinary(); xTaskCreatePinnedToCore(worker, "kt_sound", 6144, NULL, 10, NULL, 1); }
void kt_fork(void (*j)(void *), void *a) { job = j; arg = a; xSemaphoreGive(go); }
void kt_join(void) { xSemaphoreTake(done, portMAX_DELAY); }
