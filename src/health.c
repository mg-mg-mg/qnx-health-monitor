#include "health.h"

#include <math.h>
#include <stdio.h>

int thresholds_valid(const thresholds_t *t)
{
    return isfinite(t->mem_warn) && isfinite(t->mem_critical) &&
           t->mem_warn >= 0.0 && t->mem_critical > t->mem_warn &&
           ((t->jitter_warn == 0.0 && t->jitter_critical == 0.0) ||
            (isfinite(t->jitter_warn) && isfinite(t->jitter_critical) &&
             t->jitter_warn > 0.0 && t->jitter_critical > t->jitter_warn));
}

static health_t classify_axis(double value, double warn, double critical)
{
    if (value >= critical) return HEALTH_CRITICAL;
    if (value >= warn) return HEALTH_WARN;
    return HEALTH_OK;
}

health_t classify(const sample_t *sample, const thresholds_t *t)
{
    health_t mem = classify_axis(sample->mem_pct, t->mem_warn, t->mem_critical);
    health_t jitter = HEALTH_OK;
    if (t->jitter_warn > 0.0)
        jitter = classify_axis(sample->jitter_ms, t->jitter_warn, t->jitter_critical);
    return worst(mem, jitter);
}

health_t worst(health_t a, health_t b)
{
    return a > b ? a : b;
}

const char *health_name(health_t health)
{
    switch (health) {
        case HEALTH_CRITICAL: return "critical";
        case HEALTH_WARN:     return "warn";
        default:              return "ok";
    }
}

int health_self_test(void)
{
    const struct {
        double mem, jitter, jitter_warn;
        health_t expected;
    } samples[] = {
        {-1.0, 99.0, 0.0, HEALTH_OK},
        {69.9, 99.0, 0.0, HEALTH_OK},
        {70.0, 0.0, 0.0, HEALTH_WARN},
        {90.0, 0.0, 4.0, HEALTH_CRITICAL},
        {-1.0, 3.9, 4.0, HEALTH_OK},
        {-1.0, 4.0, 4.0, HEALTH_WARN},
        {70.0, 12.0, 4.0, HEALTH_CRITICAL},
    };
    const struct {
        thresholds_t thresholds;
        int valid;
    } limits[] = {
        {{0.0, 1.0, 0.0, 0.0}, 1},
        {{70.0, 90.0, 4.0, 12.0}, 1},
        {{70.0, 70.0, 0.0, 0.0}, 0},
        {{-1.0, 90.0, 0.0, 0.0}, 0},
        {{70.0, 90.0, 0.0, 12.0}, 0},
        {{70.0, 90.0, 4.0, 4.0}, 0},
        {{70.0, 90.0, 4.0, INFINITY}, 0},
    };

    for (size_t i = 0; i < sizeof(samples) / sizeof(samples[0]); i++) {
        sample_t sample = {.self_cpu_pct = 100.0, .mem_pct = samples[i].mem,
                           .jitter_ms = samples[i].jitter};
        thresholds_t t = {70.0, 90.0, samples[i].jitter_warn,
                          3.0 * samples[i].jitter_warn};
        if (classify(&sample, &t) != samples[i].expected) {
            fprintf(stderr, "healthmon: self-test classification case %zu failed\n", i + 1);
            return 1;
        }
    }
    for (size_t i = 0; i < sizeof(limits) / sizeof(limits[0]); i++) {
        if (thresholds_valid(&limits[i].thresholds) != limits[i].valid) {
            fprintf(stderr, "healthmon: self-test threshold case %zu failed\n", i + 1);
            return 1;
        }
    }
    puts("self-test: PASS");
    return 0;
}
