#ifndef HEALTH_H
#define HEALTH_H

typedef enum { HEALTH_OK, HEALTH_WARN, HEALTH_CRITICAL } health_t;

typedef struct {
    double mem_warn, mem_critical;
    double jitter_warn, jitter_critical;
} thresholds_t;

typedef struct {
    unsigned long long index, t_ms;
    long interval_ms;
    double self_cpu_pct, mem_pct, jitter_ms;
    health_t health;
} sample_t;

int thresholds_valid(const thresholds_t *thresholds);
health_t classify(const sample_t *sample, const thresholds_t *thresholds);
health_t worst(health_t a, health_t b);
const char *health_name(health_t health);
int health_self_test(void);

#endif
