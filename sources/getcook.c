#include <errno.h>
#include <stddef.h>
#include <mint/osbind.h>
#include <mint/cookie.h>
#if defined(PTLIBC_SHARED) || defined(__x86_64__) || defined(__arm__) || defined(__ptos__)
#include <mint/mintbind.h>
#define PTLIBC_COOKIE_SSYSTEM 1
#endif

#if !defined(PTLIBC_SHARED) && !defined(__x86_64__) && !defined(__arm__)
#define PTLIBC_COOKIE_JAR 1

static int get_cookie_jar(long cookie, long *p_value)
{
    long *entry = (long *)Setexc(0x5a0 / 4, (void (*)(void))-1);

    if (p_value != NULL)
        *p_value = 0;
    /* GEMDOS can return a negative error instead of the jar address. */
    if (entry == NULL || (unsigned long)entry >= (unsigned long)-32768L)
        return C_NOTFOUND;

    /* Use do/while to match the zero entry itself. */
    do {
        if (entry[0] == cookie) {
            if (p_value != NULL)
                *p_value = entry[1];
            return C_FOUND;
        }
        entry += 2;
    } while (entry[0] != 0);

    return C_NOTFOUND;
}
#endif

int Getcookie(long cookie, long *p_value)
{
#ifdef PTLIBC_COOKIE_SSYSTEM
    long value = 0;
    long result = Ssystem(S_GETCOOKIE, cookie, &value);

#ifdef PTLIBC_COOKIE_JAR
    if (result == -ENOSYS)
        return get_cookie_jar(cookie, p_value);
#endif
    if (p_value != NULL)
        *p_value = result == 0 ? value : 0;
    return result == 0 ? C_FOUND : C_NOTFOUND;
#else
    return get_cookie_jar(cookie, p_value);
#endif
}
