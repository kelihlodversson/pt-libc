#ifndef _SYS_TIME_H
#define _SYS_TIME_H 1

#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

int gettimeofday(struct timeval *tp, struct timezone *tzp);
int settimeofday(const struct timeval *, const struct timezone *);

#define ITIMER_REAL 0
#define ITIMER_VIRTUAL 1
#define ITIMER_PROF 2

struct itimerval {
    struct timeval it_interval;
    struct timeval it_value;
};

int getitimer(int, struct itimerval *);
int setitimer(int, const struct itimerval *, struct itimerval *);

#ifdef __cplusplus
}
#endif
#endif
