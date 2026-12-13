#include "format.h"

#include <stdio.h>

#define FIELDS "sample,t_ms,interval_ms,self_cpu_pct,mem_pct,jitter_ms,clock,health"

const char *metric_text(char buffer[METRIC_TEXT_SIZE], double value, const char *missing)
{
    if (value < 0.0) return missing;
    snprintf(buffer, METRIC_TEXT_SIZE, "%.2f", value);
    return buffer;
}

int emit_csv_header(void)
{
    return puts(FIELDS) == EOF || fflush(stdout) == EOF ? -1 : 0;
}

int emit_sample(const sample_t *s, int csv, const char *clock)
{
    char memory[METRIC_TEXT_SIZE];
    const char *mem = metric_text(memory, s->mem_pct, csv ? "" : "null");
    const char *format = csv ? "%llu,%llu,%ld,%.2f,%s,%.1f,%s,%s\n" :
        "{\"sample\":%llu,\"t_ms\":%llu,\"interval_ms\":%ld,"
        "\"self_cpu_pct\":%.2f,\"mem_pct\":%s,\"jitter_ms\":%.1f,"
        "\"clock\":\"%s\",\"health\":\"%s\"}\n";
    int result = printf(format, s->index, s->t_ms, s->interval_ms, s->self_cpu_pct,
                        mem, s->jitter_ms, clock, health_name(s->health));
    return result < 0 || fflush(stdout) == EOF ? -1 : 0;
}
