#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

int gettimeofday(struct timeval *tp, struct timezone *tzp);
int settimeofday(const struct timeval *, const struct timezone *);

#ifdef __cplusplus
}
#endif
