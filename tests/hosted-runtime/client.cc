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

#ifndef PTLIBC_TEST_TLS_ALIGNMENT
#define PTLIBC_TEST_TLS_ALIGNMENT 64
#endif
alignas(PTLIBC_TEST_TLS_ALIGNMENT) static thread_local int initialized = 73;
static thread_local int zeroed;
#if PTLIBC_TEST_TLS_ALIGNMENT == 4
/* Keep the small TLS block's rounded extent off the 16-byte TCB boundary. */
[[gnu::used]] static thread_local int tls_padding_first, tls_padding_second;
#endif
static int constructor_tls;

__attribute__((constructor)) static void inspect_constructor_tls()
{
    constructor_tls = initialized;
}

struct Guard {
    int value;
    ~Guard()
    {
        pthread_mutex_lock(&mutex);
        if (value != initialized || errno != 100 + value)
            order_failed = 1;
        destroyed++;
        pthread_cond_signal(&ready);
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
    check(initialized == 73 && zeroed == 0
          && ((uintptr_t)&initialized & (PTLIBC_TEST_TLS_ALIGNMENT - 1)) == 0,
          "fresh aligned thread TLS");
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

static void check_wait_arguments()
{
    alignas(4) uint32_t word = 1;
    ptos_timespec64 invalid{0, 1000000000U, 0};
    auto *unaligned = (char *)&word + 1;
    void *before = nullptr, *after = nullptr;

    check(Pwaitword(&word, 0, nullptr, CLOCK_MONOTONIC) == -EAGAIN,
          "wait observes a mismatched value");
    check(Pwaitword(&word, 1, &invalid, CLOCK_MONOTONIC) == -EINVAL &&
          Pwakeword(unaligned, 1) == -EINVAL && Pwakeword(&word, 1) == 0,
          "invalid wait leaves no registration");
    check(Pgetthreadptr(&before) == 0 && before && Psetthreadptr(unaligned) == -EINVAL &&
          Pgetthreadptr(&after) == 0 && before == after, "invalid TLS pointer leaves the binding intact");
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
    check(Fforce(0x8000, fd) == 0, "wide descriptor");
    check(fstat64(0x8000, &info) == 0 && info.st_size == 3 && Fclose(0x8000) == 0,
          "wide descriptor stat");
    check(Fseek(0, fd, 1) == 1 && Fclose(fd) == 0, "stat preserved offset");
    check(stat64(path, &info) == 0 && info.st_size == 3, "exact-path stat");
    check(stat64("C:/BATCH", &info) == 0 && S_ISDIR(info.st_mode), "directory status");
    check(stat64("C:/BATCH\\FILE1.TXT", &info) == 0 && S_ISREG(info.st_mode),
          "drive alias with mixed separators");
    check(stat64("NATIVE.DAT/file", &info) == -1 && errno == ENOTDIR, "non-directory component");
#if defined(__arm__) || defined(__m68k__)
    check(stat64("Q:/sparse", &info) == 0 && info.st_size == (1LL << 32) + 123,
          "wide provider size");
    struct stat narrow{};
    check(stat("Q:/sparse", &narrow) == -1 && errno == EOVERFLOW, "narrow size overflow");
    check(stat64("Q:/link", &info) == 0 && S_ISREG(info.st_mode), "follow link");
    check(lstat64("Q:/link", &info) == 0 && S_ISLNK(info.st_mode), "no-follow link");
    char target[16]{};
    check(readlink("Q:/link", target, sizeof(target)) == 6 &&
          memcmp(target, "sparse", 6) == 0, "read link");
    check(rename(path, "Q:/new") == -1 && errno == EXDEV, "cross-volume rename");
#endif
    fd = Fcreate(renamed, 0);
    check(fd >= 0 && Fclose(fd) == 0, "create an occupied rename target");
    check(rename(path, renamed) == -1 && errno == EACCES &&
          stat64(renamed, &info) == 0 && info.st_size == 0 &&
          stat64(path, &info) == 0 && info.st_size == 3, "FAT replacement preserves both files");
    check(remove(renamed) == 0, "remove the occupied target");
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
    pthread_t first, second, detached, sleeper;
    void *result;
    timeval original{}, advanced{}, observed{};

    check(initialized == 73 && zeroed == 0 && constructor_tls == 73, "TLS before constructors");
    check_wait_arguments();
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

    check(pthread_create(&detached, nullptr, worker, (void *)3) == 0 &&
          pthread_detach(detached) == 0, "detach a live thread");
    pthread_mutex_lock(&mutex);
    while (arrivals != 3)
        check(pthread_cond_wait(&ready, &mutex) == 0, "wait for detached arrival");
    permits = 1;
    pthread_cond_signal(&gate);
    while (destroyed != 3)
        check(pthread_cond_wait(&ready, &mutex) == 0, "wait for detached TLS destruction");
    pthread_mutex_unlock(&mutex);
    check(!order_failed, "detached TLS destruction and isolation");

    check(gettimeofday(&original, nullptr) == 0, "realtime clock");
    check(pthread_create(&sleeper, nullptr, timer, nullptr) == 0, "create timer thread");
    pthread_mutex_lock(&mutex);
    while (arrivals != 4)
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
