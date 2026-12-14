#include <dirent.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include <mint/mintbind.h>

/* This test uses elfcrt0 directly, without a GCC crtbegin object. */
extern "C" {
__attribute__((visibility("hidden"))) void *__dso_handle = &__dso_handle;
}

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t ready = PTHREAD_COND_INITIALIZER;
static pthread_cond_t gate = PTHREAD_COND_INITIALIZER;
static int arrivals, permits, completed, destroyed;
static int order_failed;

static thread_local int initialized = 73;
static thread_local int zeroed;

struct Guard {
    int value;
    ~Guard()
    {
        pthread_mutex_lock(&mutex);
        if (value != initialized || errno != 100 + value)
            order_failed = 1;
        destroyed++;
        pthread_mutex_unlock(&mutex);
    }
};

static thread_local Guard guard{++zeroed + initialized};

static void check(bool ok, const char *part)
{
    if (ok)
        return;

    Cconws("Hosted runtime failed: ");
    Cconws(part);
    Cconws("\r\n");
    Ptermgrp(1);
    for (;;)
        Syield();
}

static void *worker(void *arg)
{
    const intptr_t id = (intptr_t)arg;
    check(initialized == 73 && zeroed == 0, "fresh thread TLS");
    initialized = id;
    errno = 100 + id;
    check(guard.value == id + 1, "TLS dynamic initializer");
    guard.value = id;

    pthread_mutex_lock(&mutex);
    arrivals++;
    pthread_cond_signal(&ready);
    while (!permits)
        check(pthread_cond_wait(&gate, &mutex) == 0, "condition wait");
    permits--;
    check(errno == 100 + id && initialized == id && zeroed == 1, "TLS after wake");
    completed++;
    pthread_cond_signal(&ready);
    pthread_mutex_unlock(&mutex);
    return arg;
}

static void next_deadline(timespec &deadline, long millis)
{
    check(clock_gettime(CLOCK_MONOTONIC, &deadline) == 0, "monotonic clock");
    deadline.tv_nsec += millis * 1000000L;
    if (deadline.tv_nsec >= 1000000000L) {
        deadline.tv_sec++;
        deadline.tv_nsec -= 1000000000L;
    }
}

static void *timer(void *)
{
    timespec deadline{}, now{};
    next_deadline(deadline, 100);
    pthread_mutex_lock(&mutex);
    arrivals++;
    pthread_cond_signal(&ready);
    check(pthread_cond_clockwait(&gate, &mutex, CLOCK_MONOTONIC, &deadline) == ETIMEDOUT,
          "monotonic condition timeout");
    check(clock_gettime(CLOCK_MONOTONIC, &now) == 0 &&
          (now.tv_sec > deadline.tv_sec ||
           (now.tv_sec == deadline.tv_sec && now.tv_nsec >= deadline.tv_nsec)),
          "wait respected deadline");
    check(pthread_mutex_unlock(&mutex) == 0, "timed wait reacquired mutex");
    return nullptr;
}

static void exercise_filesystem()
{
    const char *path = "NATIVE.DAT";
    const char *renamed = "RENAMED.DAT";
    struct stat64 info{};
    ptos_stat64 compatible{};
    long fd = Fcreate(path, 0);

    check(fd >= 0 && Fwrite(fd, 3, "abc") == 3, "writable native file");
    check(Fseek(1, fd, 0) == 1, "file offset");
    check(fstat64(fd, &info) == 0 && info.st_size == 3 && S_ISREG(info.st_mode), "descriptor stat");
    check(trap_1_wwl(0x15d, (short)fd, (long)&compatible) == 0 && compatible.size == 3,
          "FreeMiNT descriptor stat");
    check(Fseek(0, fd, 1) == 1 && Fclose(fd) == 0, "stat preserved offset");
    check(stat64(path, &info) == 0 && info.st_size == 3, "exact-path stat");
    check(rename(path, renamed) == 0, "rename");
    DIR *dir = opendir(".");
    check(dir != nullptr, "directory open");
    bool found = false;
    while (dirent *entry = readdir(dir))
        if (strcmp(entry->d_name, renamed) == 0)
            found = true;
    check(closedir(dir) == 0 && found, "directory enumeration");
    check(remove(renamed) == 0, "remove");
    check(stat64(renamed, &info) == -1 && errno == ENOENT, "missing file");
}

int main()
{
    pthread_t first, second, sleeper;
    void *result;
    timeval original{}, advanced{}, observed{};

    check(initialized == 73 && zeroed == 0, "main TLS template");
    check(pthread_create(&first, nullptr, worker, (void *)1) == 0, "create first thread");
    check(pthread_create(&second, nullptr, worker, (void *)2) == 0, "create second thread");
    check(pthread_mutex_lock(&mutex) == 0, "lock main mutex");
    while (arrivals != 2)
        check(pthread_cond_wait(&ready, &mutex) == 0, "wait for arrivals");
    permits = 1;
    check(pthread_cond_signal(&gate) == 0, "wake one");
    while (completed != 1)
        check(pthread_cond_wait(&ready, &mutex) == 0, "wait for one completion");
    permits = 1;
    check(pthread_cond_broadcast(&gate) == 0, "wake rest");
    pthread_mutex_unlock(&mutex);
    check(pthread_join(first, &result) == 0 && result == (void *)1, "join first");
    check(pthread_join(second, &result) == 0 && result == (void *)2, "join second");
    check(destroyed == 2 && !order_failed && initialized == 73, "TLS destruction and isolation");

    check(gettimeofday(&original, nullptr) == 0, "realtime clock");
    check(pthread_create(&sleeper, nullptr, timer, nullptr) == 0, "create timer thread");
    pthread_mutex_lock(&mutex);
    while (arrivals != 3)
        check(pthread_cond_wait(&ready, &mutex) == 0, "wait for timer");
    advanced = original;
    advanced.tv_sec += 60;
    check(settimeofday(&advanced, nullptr) == 0 &&
          gettimeofday(&observed, nullptr) == 0 && observed.tv_sec >= advanced.tv_sec,
          "set realtime during wait");
    pthread_mutex_unlock(&mutex);
    check(pthread_join(sleeper, nullptr) == 0, "join timer");
    check(settimeofday(&original, nullptr) == 0, "restore realtime clock");

    exercise_filesystem();
    Cconws("Hosted runtime client: PASS\r\n");
    return 0;
}
