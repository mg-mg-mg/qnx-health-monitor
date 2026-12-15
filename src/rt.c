#define _POSIX_C_SOURCE 200809L

#include "rt.h"

#ifdef __APPLE__
#include <errno.h>
#endif
#include <sched.h>

int set_fifo_priority(int priority)
{
#ifdef __APPLE__
    (void)priority;
    errno = ENOTSUP;
    return -1;
#else
    struct sched_param params = {.sched_priority = priority};
    return sched_setscheduler(0, SCHED_FIFO, &params);
#endif
}
