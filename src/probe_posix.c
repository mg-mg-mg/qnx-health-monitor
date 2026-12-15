#define _POSIX_C_SOURCE 200809L
#if defined(__QNX__)
#define _QNX_SOURCE
#endif

#include "probe.h"

#include <errno.h>
#include <sys/select.h>
#include <sys/times.h>
#include <time.h>
#include <unistd.h>

int probe_monotonic(double *seconds)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) return -1;
    *seconds = (double)now.tv_sec + (double)now.tv_nsec / 1e9;
    return 0;
}

#if !defined(__QNX__)
const char *probe_clock_label(void)
{
    return PROBE_CLOCK_NAME;
}

int probe_clock_start(probe_clock_t *clock)
{
    return probe_monotonic(&clock->origin);
}

int probe_clock_read(probe_clock_t *clock, double *elapsed)
{
    double now;
    if (probe_monotonic(&now) == -1) return -1;
    *elapsed = now - clock->origin;
    return 0;
}
#endif

int probe_cpu_seconds(double *seconds)
{
    struct tms cpu;
    long ticks = sysconf(_SC_CLK_TCK);
    if (ticks <= 0) {
        errno = EIO;
        return -1;
    }
    if (times(&cpu) == (clock_t)-1) return -1;
    *seconds = ((double)cpu.tms_utime + (double)cpu.tms_stime) / (double)ticks;
    return 0;
}

// QNX reports available physical RAM through procfs, not these sysconf values.
#if !defined(__QNX__)
double probe_memory_pct(void)
{
#if defined(_SC_PHYS_PAGES) && defined(_SC_AVPHYS_PAGES)
    long total = sysconf(_SC_PHYS_PAGES);
    long available = sysconf(_SC_AVPHYS_PAGES);
    if (total > 0 && available >= 0 && available <= total)
        return 100.0 * (double)(total - available) / (double)total;
#endif
    return -1.0;
}
#endif

int probe_sleep(long interval_ms, const volatile sig_atomic_t *stopped)
{
    struct timespec delay = {interval_ms / 1000, (interval_ms % 1000) * 1000000L};
    sigset_t signals, previous;

    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    if (sigprocmask(SIG_BLOCK, &signals, &previous) == -1) return -1;

    /* Unblock inside pselect so a stop signal cannot arrive just before the wait. */
    int status = *stopped ? 0 : pselect(0, NULL, NULL, NULL, &delay, &previous);
    int saved_errno = errno;
    if (sigprocmask(SIG_SETMASK, &previous, NULL) == -1) return -1;
    if (status == -1 && saved_errno != EINTR) {
        errno = saved_errno;
        return -1;
    }
    return 0;
}
