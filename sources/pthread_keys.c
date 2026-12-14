#include <features.h>

#ifdef __PTLIBC_NATIVE_THREADS
#include <errno.h>
#include "thread_internal.h"

static struct {
    pthread_key_t key;
    thread_destructor destructor;
    int active;
} keys[PTHREAD_KEYS_MAX];

static pthread_mutex_t key_lock = PTHREAD_MUTEX_INITIALIZER;

int pthread_key_create(pthread_key_t *out, void (*destructor)(void *))
{
    unsigned i;
    int error = EAGAIN;

    pthread_mutex_lock(&key_lock);
    for (i = 0; i < PTHREAD_KEYS_MAX; i++) {
        if (keys[i].active || keys[i].key > UINT32_MAX - PTHREAD_KEYS_MAX)
            continue;
        keys[i].key = keys[i].key ? keys[i].key + PTHREAD_KEYS_MAX : i + PTHREAD_KEYS_MAX;
        keys[i].destructor = destructor;
        keys[i].active = 1;
        *out = keys[i].key;
        error = 0;
        break;
    }
    pthread_mutex_unlock(&key_lock);
    return error;
}

int pthread_key_delete(pthread_key_t key)
{
    unsigned i = key % PTHREAD_KEYS_MAX;
    int error = EINVAL;

    pthread_mutex_lock(&key_lock);
    if (keys[i].active && keys[i].key == key) {
        keys[i].active = 0;
        keys[i].destructor = NULL;
        error = 0;
    }
    pthread_mutex_unlock(&key_lock);
    return error;
}

void *pthread_getspecific(pthread_key_t key)
{
    pthread_t thread = pthread_self();
    unsigned i = key % PTHREAD_KEYS_MAX;
    void *result = NULL;

    pthread_mutex_lock(&key_lock);
    if (keys[i].active && keys[i].key == key && thread->specific[i].key == key)
        result = thread->specific[i].value;
    pthread_mutex_unlock(&key_lock);
    return result;
}

int pthread_setspecific(pthread_key_t key, const void *value)
{
    pthread_t thread = pthread_self();
    unsigned i = key % PTHREAD_KEYS_MAX;
    int error = EINVAL;

    pthread_mutex_lock(&key_lock);
    if (keys[i].active && keys[i].key == key) {
        thread->specific[i].key = key;
        thread->specific[i].value = (void *)value;
        error = 0;
    }
    pthread_mutex_unlock(&key_lock);
    return error;
}

void __ptos_run_key_destructors(pthread_t thread)
{
    unsigned pass;

    for (pass = 0; pass < PTHREAD_DESTRUCTOR_ITERATIONS; pass++) {
        unsigned i;
        int called = 0;

        for (i = 0; i < PTHREAD_KEYS_MAX; i++) {
            void *object = thread->specific[i].value;
            thread_destructor destructor = NULL;

            if (!object)
                continue;
            pthread_mutex_lock(&key_lock);
            if (keys[i].active && keys[i].key == thread->specific[i].key)
                destructor = keys[i].destructor;
            thread->specific[i].value = NULL;
            pthread_mutex_unlock(&key_lock);
            if (destructor) {
                destructor(object);
                called = 1;
            }
        }
        if (!called)
            return;
    }
}
#endif
