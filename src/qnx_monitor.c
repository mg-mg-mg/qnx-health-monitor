/*
 * qnx-health-monitor — a small POSIX health monitor for QNX 8.0 targets.
 *
 * Samples process CPU use and system memory pressure, classifies each
 * sample as ok / warn / critical, and emits one JSON object per line so
 * the output can be piped into a logger or a host-side dashboard.
 *
 * Only POSIX interfaces are used (sysconf, times, clock_gettime,
 * nanosleep), so the same source builds with the QNX SDP 8.0 qcc
 * driver for a QEMU/hardware target and with a host cc for testing.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/times.h>

typedef enum { HEALTH_OK, HEALTH_WARN, HEALTH_CRITICAL } health_t;

static health_t classify(double cpu_pct, double mem_pct) {
    if (cpu_pct > 90.0 || mem_pct > 90.0) return HEALTH_CRITICAL;
    if (cpu_pct > 70.0 || mem_pct > 70.0) return HEALTH_WARN;
    return HEALTH_OK;
}

static const char *health_name(health_t h) {
    switch (h) {
        case HEALTH_CRITICAL: return "critical";
        case HEALTH_WARN:     return "warn";
        default:              return "ok";
    }
}

/* Percentage of physical memory currently in use, or -1 if unknown.
 * _SC_PHYS_PAGES / _SC_AVPHYS_PAGES are not POSIX and may be absent on
 * QNX; guard them so the qcc build cannot fail on a missing constant.
 * When absent, mem_pct is reported as -1 and health uses CPU only. */
static double memory_used_pct(void) {
#if defined(_SC_PHYS_PAGES) && defined(_SC_AVPHYS_PAGES)
    long total = sysconf(_SC_PHYS_PAGES);
    long avail = sysconf(_SC_AVPHYS_PAGES);
    if (total <= 0 || avail < 0 || avail > total) return -1.0;
    return 100.0 * (double)(total - avail) / (double)total;
#else
    return -1.0;
#endif
}

static double now_seconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static double process_cpu_seconds(void) {
    struct tms t;
    long ticks = sysconf(_SC_CLK_TCK);
    if (times(&t) == (clock_t)-1 || ticks <= 0) return -1.0;
    return (double)(t.tms_utime + t.tms_stime) / (double)ticks;
}

static int self_test(void) {
    int fails = 0;
    struct { double cpu, mem; health_t want; } cases[] = {
        {10, 10, HEALTH_OK}, {70, 70, HEALTH_OK},
        {71, 10, HEALTH_WARN}, {10, 85, HEALTH_WARN},
        {95, 10, HEALTH_CRITICAL}, {10, 91, HEALTH_CRITICAL},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        if (classify(cases[i].cpu, cases[i].mem) != cases[i].want) {
            printf("FAIL cpu=%.0f mem=%.0f\n", cases[i].cpu, cases[i].mem);
            fails++;
        }
    }
    printf("self-test: %s (%zu cases)\n", fails ? "FAIL" : "PASS",
           sizeof(cases) / sizeof(cases[0]));
    return fails ? 1 : 0;
}

int main(int argc, char **argv) {
    int samples = 5;
    long interval_ms = 1000;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--self-test") == 0) return self_test();
        if (strcmp(argv[i], "--samples") == 0 && i + 1 < argc)
            samples = atoi(argv[++i]);
        else if (strcmp(argv[i], "--interval-ms") == 0 && i + 1 < argc)
            interval_ms = atol(argv[++i]);
        else {
            fprintf(stderr,
                "usage: %s [--samples N] [--interval-ms MS] [--self-test]\n",
                argv[0]);
            return 2;
        }
    }
    if (samples < 1) samples = 1;
    if (interval_ms < 0) interval_ms = 0;

    double prev_wall = now_seconds();
    double prev_cpu = process_cpu_seconds();
    for (int i = 0; i < samples; i++) {
        if (i > 0) {
            struct timespec req = { interval_ms / 1000,
                                    (interval_ms % 1000) * 1000000L };
            nanosleep(&req, NULL);
        }
        double wall = now_seconds();
        double cpu = process_cpu_seconds();
        double cpu_pct = 0.0;
        if (cpu >= 0 && prev_cpu >= 0 && wall > prev_wall)
            cpu_pct = 100.0 * (cpu - prev_cpu) / (wall - prev_wall);
        double mem_pct = memory_used_pct();
        printf("{\"sample\":%d,\"cpu_pct\":%.1f,\"mem_pct\":%.1f,"
               "\"health\":\"%s\"}\n",
               i, cpu_pct, mem_pct,
               health_name(classify(cpu_pct, mem_pct < 0 ? 0 : mem_pct)));
        fflush(stdout);
        prev_wall = wall;
        prev_cpu = cpu;
    }
    return 0;
}
