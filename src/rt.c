#define _POSIX_C_SOURCE 200809L

#include "rt.h"

#include <sched.h>

int set_fifo_priority(int priority)
{
    struct sched_param params = {.sched_priority = priority};
    return sched_setscheduler(0, SCHED_FIFO, &params);
}
