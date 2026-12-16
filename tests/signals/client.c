#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/time.h>

static volatile sig_atomic_t caught;

static void __CDECL catch_signal(int sig)
{
    caught = sig;
}

#define CHECK(condition) do { \
    if (!(condition)) { \
        printf("Signals failed: line %d, errno %d\n", __LINE__, errno); \
        return 1; \
    } \
} while (0)

int main(void)
{
    struct sigaction action = {catch_signal, 0, SA_NODEFER};
    struct sigaction old;
    struct itimerval timer = {{0, 0}, {0, 1}};
    sigset_t mask, pending, unblocked;

    CHECK(sigemptyset(&mask) == 0 && sigemptyset(&unblocked) == 0);
    CHECK(sigaddset(&mask, SIGALRM) == 0 && sigaddset(&mask, SIGPWR) == 0);
    CHECK(pthread_sigmask(SIG_BLOCK, &mask, NULL) == 0);
    CHECK(sigaction(SIGALRM, &action, &old) == 0 && old.sa_handler == SIG_DFL);
    CHECK(sigaction(SIGALRM, NULL, &old) == 0 && old.sa_handler == catch_signal &&
          old.sa_flags == SA_NODEFER);
    CHECK(sigprocmask(SIG_SETMASK, NULL, &pending) == 0 && pending == mask);
    CHECK(raise(SIGALRM) == 0 && caught == 0);
    CHECK(sigpending(&pending) == 0 && sigismember(&pending, SIGALRM) == 1);
    CHECK(sigsuspend(&unblocked) == -1 && errno == EINTR && caught == SIGALRM);
    CHECK(sigprocmask(SIG_SETMASK, NULL, &pending) == 0 && pending == mask);

    caught = 0;
    CHECK(setitimer(ITIMER_REAL, &timer, &timer) == 0);
    CHECK(timer.it_value.tv_sec == 0 && timer.it_value.tv_usec == 0);
    CHECK(sigsuspend(&unblocked) == -1 && errno == EINTR && caught == SIGALRM);
    CHECK(getitimer(ITIMER_REAL, &timer) == 0);
    CHECK(timer.it_value.tv_sec == 0 && timer.it_value.tv_usec == 0);
    timer.it_value.tv_usec = 1000000;
    CHECK(setitimer(ITIMER_REAL, &timer, NULL) == -1 && errno == EINVAL);
    errno = EDOM;
    CHECK(pthread_sigmask(-1, &mask, NULL) == EINVAL && errno == EDOM);
    CHECK(sigprocmask(SIG_UNBLOCK, &mask, &pending) == 0 && pending == mask);
    puts("Signals client: PASS");
    return 0;
}
