#include <features.h>

#ifdef __PTLIBC_NATIVE_THREADS
#include <errno.h>
#include <time.h>
#include <sys/time.h>
#include <mint/mintbind.h>

static int read_clock(clockid_t clock, ptos_timespec64 *out)
{
    long result;

    if (clock != CLOCK_REALTIME && clock != CLOCK_MONOTONIC)
        return EINVAL;
    result = Tclock_gettime64(clock, out);
    if (result == -ENOSYS && clock == CLOCK_REALTIME) {
        struct timeval tv;
        if (gettimeofday(&tv, NULL) < 0)
            return errno;
        *out = (ptos_timespec64){tv.tv_sec, tv.tv_usec * 1000UL, 0};
        return 0;
    }
    return result < 0 ? -result : 0;
}

int clock_gettime(clockid_t clock, struct timespec *out)
{
    ptos_timespec64 now;
    int error = out ? read_clock(clock, &now) : EFAULT;

    if (!error && (now.seconds < INT32_MIN || now.seconds > INT32_MAX))
        error = EOVERFLOW;
    if (error) {
        errno = error;
        return -1;
    }
    out->tv_sec = now.seconds;
    out->tv_nsec = now.nanoseconds;
    return 0;
}

int clock_getres(clockid_t clock, struct timespec *out)
{
    ptos_timespec64 sample;
    long result;
    int legacy;

    if (clock != CLOCK_REALTIME && clock != CLOCK_MONOTONIC) {
        errno = EINVAL;
        return -1;
    }
    result = Tclock_gettime64(clock, &sample);
    legacy = result == -ENOSYS && clock == CLOCK_REALTIME;
    if (result < 0 && !legacy) {
        errno = -result;
        return -1;
    }
    if (out) {
        out->tv_sec = legacy ? 2 : 0;
        out->tv_nsec = legacy ? 0 : clock == CLOCK_MONOTONIC ? 5000000L : 20000000L;
    }
    return 0;
}

int clock_nanosleep(clockid_t clock, int flags, const struct timespec *req,
                    struct timespec *remaining)
{
    volatile uint32_t word __attribute__((aligned(4))) = 0;
    ptos_timespec64 deadline, now;
    long result;
    int error;

    if (!req || req->tv_sec < 0 || req->tv_nsec < 0 || req->tv_nsec >= 1000000000L ||
        (flags != 0 && flags != TIMER_ABSTIME) ||
        (clock != CLOCK_REALTIME && clock != CLOCK_MONOTONIC))
        return EINVAL;
    deadline = (ptos_timespec64){req->tv_sec, req->tv_nsec, 0};
    if (!flags) {
        /* Elapsed sleeps use the same domain even when CLOCK_REALTIME was
         * requested. A wall clock adjustment must not shorten the sleep. */
        clock = CLOCK_MONOTONIC;
        error = read_clock(clock, &now);
        if (error)
            return error;
        deadline.seconds += now.seconds;
        deadline.nanoseconds += now.nanoseconds;
        if (deadline.nanoseconds >= 1000000000UL) {
            deadline.nanoseconds -= 1000000000UL;
            ++deadline.seconds;
        }
    }
    result = Pwaitword(&word, 0, &deadline, clock);
    if (result == -ETIMEDOUT)
        return 0;
    if (result == -EINTR && !flags && remaining && !read_clock(clock, &now)) {
        int64_t sec = deadline.seconds - now.seconds;
        long nsec = (long)deadline.nanoseconds - now.nanoseconds;
        if (nsec < 0) {
            nsec += 1000000000L;
            --sec;
        }
        remaining->tv_sec = sec < 0 ? 0 : sec;
        remaining->tv_nsec = sec < 0 ? 0 : nsec;
    }
    return result < 0 ? -result : 0;
}

int nanosleep(const struct timespec *req, struct timespec *remaining)
{
    int error = clock_nanosleep(CLOCK_MONOTONIC, 0, req, remaining);

    if (!error)
        return 0;
    errno = error;
    return -1;
}
#endif
