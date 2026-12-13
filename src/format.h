#ifndef FORMAT_H
#define FORMAT_H

#include "health.h"

#define METRIC_TEXT_SIZE 64

const char *metric_text(char buffer[METRIC_TEXT_SIZE], double value, const char *missing);
int emit_csv_header(void);
int emit_sample(const sample_t *sample, int csv, const char *clock);

#endif
