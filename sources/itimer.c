#include <errno.h>
#include <sys/time.h>
#include <mint/mintbind.h>

static int to_milliseconds(const struct timeval *time, int32_t *value)
{
    int32_t fraction;

    if (time->tv_sec < 0 || time->tv_usec < 0 || time->tv_usec >= 1000000L)
        return EINVAL;
    fraction = (time->tv_usec + 999L) / 1000L;
    if (time->tv_sec > (INT32_MAX - fraction) / 1000)
        return EOVERFLOW;
    *value = (int32_t)time->tv_sec * 1000 + fraction;
    return 0;
}

static struct timeval from_milliseconds(int32_t value)
{
    struct timeval time = {value / 1000, (value % 1000) * 1000L};

    return time;
}

static int read_or_set_timer(int which, const struct itimerval *new_value,
                             struct itimerval *old_value)
{
    int32_t interval, value, old_interval, old_delay;
    int error = 0;
    long result;

    if (which != ITIMER_REAL && which != ITIMER_VIRTUAL && which != ITIMER_PROF)
        error = EINVAL;
    if (!error && new_value) {
        error = to_milliseconds(&new_value->it_interval, &interval);
        if (!error)
            error = to_milliseconds(&new_value->it_value, &value);
    }
    if (error) {
        errno = error;
        return -1;
    }
    result = Tsetitimer(which, new_value ? &interval : NULL, new_value ? &value : NULL,
                        old_value ? &old_interval : NULL, old_value ? &old_delay : NULL);
    if (result < 0) {
        errno = -result;
        return -1;
    }
    if (old_value) {
        old_value->it_interval = from_milliseconds(old_interval);
        old_value->it_value = from_milliseconds(old_delay);
    }
    return 0;
}

int getitimer(int which, struct itimerval *value)
{
    if (!value) {
        errno = EFAULT;
        return -1;
    }
    return read_or_set_timer(which, NULL, value);
}

int setitimer(int which, const struct itimerval *value, struct itimerval *old_value)
{
    if (!value) {
        errno = EFAULT;
        return -1;
    }
    return read_or_set_timer(which, value, old_value);
}
