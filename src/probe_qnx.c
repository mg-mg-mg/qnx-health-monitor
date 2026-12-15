#if defined(__QNX__)
#define _POSIX_C_SOURCE 200809L
#define _QNX_SOURCE

#include "probe.h"

#include <errno.h>
#include <string.h>
#include <sys/neutrino.h>
#include <sys/stat.h>
#include <sys/syspage.h>
#include <time.h>

/*
 * Calibration window: one deliberate 250 ms wait at start-up, measured with
 * both the QNX cycle counter and CLOCK_MONOTONIC. The ratio is the counter
 * frequency, so every later timestamp comes from ClockCycles() alone. A long
 * single window is used instead of a short first sample gap because a short
 * gap makes the ratio noisy, and instead of SYSPAGE_ENTRY(qtime) because that
 * would tie the build to the syspage layout. If the window yields no usable
 * ratio (counter not advancing), the clock falls back to CLOCK_MONOTONIC and
 * the caller is told through the return value of probe_clock_seconds().
 */
#define CALIBRATION_MS 250

/* Set once calibration succeeds; the clock label reports which source drives
 * the timestamps, so a fallback run is never labelled as a cycle-counter run. */
static int calibrated;

int probe_clock_start(probe_clock_t *clock)
{
    double before;
    if (probe_monotonic(&before) == -1) return -1;
    uint64_t first_cycle = ClockCycles();
    struct timespec window = { CALIBRATION_MS / 1000,
                               (CALIBRATION_MS % 1000) * 1000000L };
    while (nanosleep(&window, &window) == -1) {
        if (errno != EINTR) return -1;
    }
    double after;
    if (probe_monotonic(&after) == -1) return -1;
    uint64_t last_cycle = ClockCycles();
    double span = after - before;
    clock->origin = after;
    clock->first_cycle = last_cycle;
    clock->cycles_per_second = 0.0;
    if (span > 0.0 && last_cycle > first_cycle)
        clock->cycles_per_second = (double)(last_cycle - first_cycle) / span;
    calibrated = clock->cycles_per_second > 0.0;
    return 0;
}

const char *probe_clock_label(void)
{
    return calibrated ? PROBE_CLOCK_NAME : "qnx-monotonic";
}

int probe_clock_read(probe_clock_t *clock, double *elapsed)
{
    if (clock->cycles_per_second > 0.0) {
        uint64_t cycles = ClockCycles() - clock->first_cycle;
        *elapsed = (double)cycles / clock->cycles_per_second;
        return 0;
    }
    double now;
    if (probe_monotonic(&now) == -1) return -1;
    *elapsed = now - clock->origin;
    return 0;
}
double probe_memory_pct(void)
{
    const struct asinfo_entry *entries = SYSPAGE_ENTRY(asinfo);
    const char *names = SYSPAGE_ENTRY(strings)->data;
    size_t count = SYSPAGE_ENTRY_SIZE(asinfo) / sizeof(*entries);
    uint64_t total = 0;
    struct stat proc;

    /* QNX procfs reports free physical memory in the /proc directory size. */
    if (stat("/proc", &proc) != 0 || proc.st_size < 0) return -1.0;
    for (size_t i = 0; i < count; ++i) {
        const struct asinfo_entry *entry = &entries[i];
        if (strcmp(names + entry->name, "ram") != 0) continue;
        if (entry->end < entry->start) return -1.0;
        uint64_t span = entry->end - entry->start;
        if (UINT64_MAX - total <= span) return -1.0;
        total += span + 1;
    }
    uint64_t available = (uint64_t)proc.st_size;
    if (!total || available > total) return -1.0;
    return 100.0 * (double)(total - available) / (double)total;
}
#else
/* The host gets its clock from probe_posix.c and needs no QNX headers. */
#endif
