#ifndef PROBE_H
#define PROBE_H

#include <signal.h>

#if defined(__QNX__)
#include <stdint.h>
#define PROBE_CLOCK_NAME "qnx"
#else
#define PROBE_CLOCK_NAME "posix"
#endif

typedef struct {
    double origin;
#if defined(__QNX__)
    uint64_t first_cycle;
    double cycles_per_second;
#endif
} probe_clock_t;

int probe_monotonic(double *seconds);
int probe_clock_start(probe_clock_t *clock);
int probe_clock_read(probe_clock_t *clock, double *elapsed);
int probe_cpu_seconds(double *seconds);
double probe_memory_pct(void);
int probe_sleep(long interval_ms, const volatile sig_atomic_t *stopped);
const char *probe_clock_label(void);

#endif
