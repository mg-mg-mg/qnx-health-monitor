#define _POSIX_C_SOURCE 200809L
#if defined(__QNX__)
#define _QNX_SOURCE
#endif

#include "format.h"
#include "health.h"
#include "probe.h"
#include "rt.h"

#include <errno.h>
#include <getopt.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    long samples, interval_ms, priority;
    thresholds_t thresholds;
    health_t fail_on;
    int csv, quiet, no_summary, action;
} options_t;

typedef struct {
    unsigned long long samples;
    health_t worst;
    double max_cpu, max_mem, max_jitter;
} summary_t;

static volatile sig_atomic_t stopped;

static void stop_sampling(int signum)
{
    (void)signum;
    stopped = 1;
}

static int install_handlers(void)
{
    struct sigaction action = {.sa_handler = stop_sampling};
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGTERM, &action, NULL) == -1) return -1;
    action.sa_handler = SIG_IGN;
    return sigaction(SIGPIPE, &action, NULL);
}

static int parse_count(const char *arg, long *value)
{
    char *end;
    errno = 0;
    *value = strtol(arg, &end, 10);
    return errno == 0 && end != arg && *end == '\0' && *value >= 0;
}

static int parse_number(const char *arg, double *value)
{
    char *end;
    errno = 0;
    *value = strtod(arg, &end);
    return errno == 0 && end != arg && *end == '\0' && isfinite(*value);
}

static int parse_args(int argc, char **argv, options_t *o)
{
    enum { WARN = 256, CRITICAL, JITTER_WARN, JITTER_CRITICAL,
           FAIL_ON, NO_SUMMARY, RT, SELF_TEST };
    static const struct option options[] = {
        {"samples", required_argument, NULL, 'n'},
        {"interval-ms", required_argument, NULL, 'i'},
        {"warn", required_argument, NULL, WARN},
        {"critical", required_argument, NULL, CRITICAL},
        {"jitter-warn", required_argument, NULL, JITTER_WARN},
        {"jitter-critical", required_argument, NULL, JITTER_CRITICAL},
        {"fail-on", required_argument, NULL, FAIL_ON},
        {"format", required_argument, NULL, 'f'},
        {"no-summary", no_argument, NULL, NO_SUMMARY},
        {"rt", required_argument, NULL, RT},
        {"quiet", no_argument, NULL, 'q'},
        {"version", no_argument, NULL, 'v'},
        {"help", no_argument, NULL, 'h'},
        {"self-test", no_argument, NULL, SELF_TEST},
        {NULL, 0, NULL, 0}
    };

    opterr = 0;
    int opt;
    while ((opt = getopt_long(argc, argv, "n:wi:f:qvh", options, NULL)) != -1) {
        switch (opt) {
            case 'n': if (!parse_count(optarg, &o->samples)) return 0; break;
            case 'w': o->samples = 0; break;
            case 'i': if (!parse_count(optarg, &o->interval_ms)) return 0; break;
            case WARN: if (!parse_number(optarg, &o->thresholds.mem_warn)) return 0; break;
            case CRITICAL: if (!parse_number(optarg, &o->thresholds.mem_critical)) return 0; break;
            case JITTER_WARN:
                if (!parse_number(optarg, &o->thresholds.jitter_warn) ||
                    o->thresholds.jitter_warn <= 0.0) return 0;
                break;
            case JITTER_CRITICAL:
                if (!parse_number(optarg, &o->thresholds.jitter_critical) ||
                    o->thresholds.jitter_critical <= 0.0) return 0;
                break;
            case FAIL_ON:
                if (strcmp(optarg, "never") == 0) o->fail_on = HEALTH_OK;
                else if (strcmp(optarg, "warn") == 0) o->fail_on = HEALTH_WARN;
                else if (strcmp(optarg, "critical") == 0) o->fail_on = HEALTH_CRITICAL;
                else return 0;
                break;
            case 'f':
                if (strcmp(optarg, "csv") == 0) o->csv = 1;
                else if (strcmp(optarg, "json") == 0) o->csv = 0;
                else return 0;
                break;
            case NO_SUMMARY: o->no_summary = 1; break;
            case RT:
                if (!parse_count(optarg, &o->priority) || o->priority > INT_MAX) return 0;
                break;
            case 'q': o->quiet = 1; break;
            case 'v': case 'h': case SELF_TEST: o->action = opt; break;
            default: return 0;
        }
    }

    if (o->thresholds.jitter_critical == 0.0)
        o->thresholds.jitter_critical = 3.0 * o->thresholds.jitter_warn;
    return optind == argc && thresholds_valid(&o->thresholds);
}

static void print_help(void)
{
    puts("Usage: healthmon [options]\n"
         "  -n, --samples N          samples (default 5, 0 watches until stopped)\n"
         "  -w                     watch continuously, like --samples 0\n"
         "  -i, --interval-ms MS    interval (default 1000)\n"
         "      --warn PCT          memory warn threshold (default 70)\n"
         "      --critical PCT      memory critical threshold (default 90)\n"
         "      --jitter-warn MS    enable jitter health at this threshold\n"
         "      --jitter-critical MS  critical jitter (default 3x jitter warn)\n"
         "      --fail-on MODE      never, warn, or critical (default never)\n"
         "  -f, --format FMT        json or csv (default json)\n"
         "      --no-summary       suppress the stderr summary\n"
         "      --rt PRIO          try SCHED_FIFO before sampling\n"
         "  -q, --quiet            suppress samples and the CSV header\n"
         "  -v, --version          show the version and clock source\n"
         "  -h, --help             show this help\n"
         "      --self-test        run unit checks");
}

static int io_error(const char *operation)
{
    fprintf(stderr, "healthmon: %s: %s\n", operation, strerror(errno));
    return 2;
}

static int take_samples(const options_t *o, summary_t *summary)
{
    if (o->csv && !o->quiet && emit_csv_header() == -1)
        return io_error("write stdout");

    probe_clock_t clock;
    double previous_cpu;
    if (probe_cpu_seconds(&previous_cpu) == -1) return io_error("read process CPU");
    if (probe_clock_start(&clock) == -1) return io_error("start sampling clock");
    const char *clock_name = probe_clock_label();

    double previous_elapsed = 0.0;
    while (!stopped && (o->samples == 0 || summary->samples < (unsigned long long)o->samples)) {
        double elapsed = 0.0, cpu = previous_cpu;
        if (summary->samples > 0) {
            if (probe_sleep(o->interval_ms, &stopped) == -1) return io_error("sleep");
            if (stopped) break;
            if (probe_clock_read(&clock, &elapsed) == -1) return io_error("read sampling clock");
            if (probe_cpu_seconds(&cpu) == -1) return io_error("read process CPU");
        }

        double gap = elapsed - previous_elapsed;
        double lateness_ms = gap * 1000.0 - (double)o->interval_ms;
        sample_t sample = {
            .index = summary->samples,
            .t_ms = (unsigned long long)(elapsed * 1000.0),
            .interval_ms = o->interval_ms,
            .self_cpu_pct = gap > 0.0 && cpu > previous_cpu ? 100.0 * (cpu - previous_cpu) / gap : 0.0,
            .mem_pct = probe_memory_pct(),
            .jitter_ms = lateness_ms > 0.0 ? lateness_ms : 0.0
        };
#if defined(__QNX__)
        if (sample.mem_pct < 0.0) {
            fputs("healthmon: QNX physical memory reading unavailable\n", stderr);
            return 2;
        }
#endif
        sample.health = classify(&sample, &o->thresholds);
        if (!o->quiet && emit_sample(&sample, o->csv, clock_name) == -1)
            return io_error("write stdout");

        summary->samples++;
        summary->worst = worst(summary->worst, sample.health);
        if (sample.self_cpu_pct > summary->max_cpu) summary->max_cpu = sample.self_cpu_pct;
        if (sample.mem_pct > summary->max_mem) summary->max_mem = sample.mem_pct;
        if (sample.jitter_ms > summary->max_jitter) summary->max_jitter = sample.jitter_ms;
        previous_elapsed = elapsed;
        previous_cpu = cpu;
    }
    return 0;
}

static int print_summary(const options_t *o, const summary_t *s)
{
    char cpu[METRIC_TEXT_SIZE], mem[METRIC_TEXT_SIZE], jitter[METRIC_TEXT_SIZE];
    int written = fprintf(stderr,
        "summary samples=%llu worst=%s max_self_cpu_pct=%s max_mem_pct=%s "
        "max_jitter_ms=%s interval_ms=%ld clock=%s fail_on=%s\n",
        s->samples, health_name(s->worst), metric_text(cpu, s->max_cpu, "null"),
        metric_text(mem, s->max_mem, "null"), metric_text(jitter, s->max_jitter, "null"),
        o->interval_ms, probe_clock_label(),
        o->fail_on == HEALTH_OK ? "never" : health_name(o->fail_on));
    return written < 0 || fflush(stderr) == EOF ? io_error("write summary") : 0;
}

int main(int argc, char **argv)
{
    options_t o = {
        .samples = 5, .interval_ms = 1000, .priority = -1,
        .thresholds = {70.0, 90.0, 0.0, 0.0}
    };
    if (!parse_args(argc, argv, &o)) {
        fputs("healthmon: invalid arguments (see --help)\n", stderr);
        return 2;
    }
    if (install_handlers() == -1) return io_error("install signal handlers");

    if (o.action) {
        int status = 0;
        if (o.action == 'h') print_help();
        else if (o.action == 'v') puts("healthmon 1.0 clock=" PROBE_CLOCK_NAME);
        else status = health_self_test();
        return fflush(stdout) == EOF || ferror(stdout) ? io_error("write stdout") : status;
    }

    if (o.priority >= 0 && set_fifo_priority((int)o.priority) == -1)
        fprintf(stderr, "healthmon: warning: SCHED_FIFO priority %ld: %s\n",
                o.priority, strerror(errno));

    summary_t summary = {.max_cpu = -1.0, .max_mem = -1.0, .max_jitter = -1.0};
    int status = take_samples(&o, &summary);
    if (!o.no_summary && print_summary(&o, &summary) != 0) return 2;
    if (status != 0) return status;
    if (o.samples > 0 && summary.samples < (unsigned long long)o.samples) {
        fputs("healthmon: interrupted before all requested samples were collected\n", stderr);
        return 2;
    }
    if (o.fail_on == HEALTH_CRITICAL && summary.worst == HEALTH_CRITICAL) return 3;
    if (o.fail_on == HEALTH_WARN && summary.worst >= HEALTH_WARN) return 4;
    return 0;
}
