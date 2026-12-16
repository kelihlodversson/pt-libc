#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <mint/mintbind.h>

/* Psigaction uses this packed layout on all three kernel ABIs. */
struct mint_sigaction {
    uint32_t handler;
    uint32_t mask;
    uint16_t flags;
} __attribute__((packed));

static int signal_error(int error)
{
    errno = error;
    return -1;
}

static int valid_signal(int sig)
{
    return sig > 0 && sig < NSIG;
}

/* A mask may have bit 31 set. Valid masks exclude SIGSTOP, so they cannot
 * overlap the small negative GEMDOS error range. */
static int mask_error(long result)
{
    return result < 0 && result >= -32767L ? (int)-result : 0;
}

int sigemptyset(sigset_t *set)
{
    *set = 0;
    return 0;
}

int sigfillset(sigset_t *set)
{
    *set = UINT32_MAX & ~UINT32_C(1);
    return 0;
}

int sigaddset(sigset_t *set, int sig)
{
    if (!valid_signal(sig))
        return signal_error(EINVAL);
    *set |= UINT32_C(1) << sig;
    return 0;
}

int sigdelset(sigset_t *set, int sig)
{
    if (!valid_signal(sig))
        return signal_error(EINVAL);
    *set &= ~(UINT32_C(1) << sig);
    return 0;
}

int sigismember(const sigset_t *set, int sig)
{
    if (!valid_signal(sig))
        return signal_error(EINVAL);
    return (*set & (UINT32_C(1) << sig)) != 0;
}

static int change_mask(int how, const sigset_t *set, sigset_t *old_set)
{
    long result;
    int error;

    if (!set || how == SIG_BLOCK) {
        result = Psigblock(set ? *set : 0);
    } else if (how == SIG_SETMASK) {
        result = Psigsetmask(*set);
    } else if (how == SIG_UNBLOCK) {
        result = Psigblock(0);
        error = mask_error(result);
        if (error)
            return error;
        result = Psigsetmask((sigset_t)result & ~*set);
    } else {
        return EINVAL;
    }
    error = mask_error(result);
    if (!error && old_set)
        *old_set = (sigset_t)result;
    return error;
}

int sigprocmask(int how, const sigset_t *set, sigset_t *old_set)
{
    int error = change_mask(how, set, old_set);

    return error ? signal_error(error) : 0;
}

int pthread_sigmask(int how, const sigset_t *set, sigset_t *old_set)
{
    return change_mask(how, set, old_set);
}

int sigpending(sigset_t *set)
{
    long result = Psigpending();
    int error = mask_error(result);

    if (error)
        return signal_error(error);
    *set = (sigset_t)result;
    return 0;
}

int sigsuspend(const sigset_t *set)
{
    /* The compatibility macro Psigpause discards the kernel return value. */
    long result = trap_1_wl(0x136, (unsigned long)*set);

    return signal_error(result < 0 ? (int)-result : EINTR);
}

int sigaction(int sig, const struct sigaction *action, struct sigaction *old_action)
{
    struct mint_sigaction wire_action, wire_old;
    sigset_t restore = 0;
    long result;

    if (!valid_signal(sig))
        return signal_error(EINVAL);
    if (action) {
        sigset_t mask;

        if (action->sa_handler == SIG_ERR || sig == SIGKILL || sig == SIGSTOP ||
            ((unsigned int)action->sa_flags & ~(SA_NOCLDSTOP | SA_NODEFER | SA_RESETHAND)))
            return signal_error(EINVAL);
#if defined(__mc68000__) && defined(__MSHORT__)
        /* The kernel places a 32-bit argument on the m68k signal stack. */
        if (action->sa_handler != SIG_DFL && action->sa_handler != SIG_IGN)
            return signal_error(EOPNOTSUPP);
#endif
        if (sigprocmask(SIG_BLOCK, NULL, &mask) < 0)
            return -1;
        restore = mask & (UINT32_C(1) << sig);
        wire_action.handler = (uintptr_t)action->sa_handler;
        wire_action.mask = action->sa_mask;
        wire_action.flags = action->sa_flags;
    }
    result = Psigaction(sig, action ? &wire_action : NULL, old_action ? &wire_old : NULL);
    if (result < 0)
        return signal_error(-result);
    /* MiNT unblocks this signal when installing its disposition. */
    if (restore && sigprocmask(SIG_BLOCK, &restore, NULL) < 0)
        return -1;
    if (old_action) {
        old_action->sa_handler = (__sighandler_t)(uintptr_t)wire_old.handler;
        old_action->sa_mask = wire_old.mask;
        old_action->sa_flags = wire_old.flags;
    }
    return 0;
}

__sighandler_t signal(int sig, __sighandler_t handler)
{
    struct sigaction action = {handler, 0, 0};
    struct sigaction old;

    return sigaction(sig, &action, &old) < 0 ? SIG_ERR : old.sa_handler;
}

int kill(pid_t pid, int sig)
{
    int result;

    if (sig < 0 || sig >= NSIG)
        return signal_error(EINVAL);
    if (pid < INT16_MIN || pid > INT16_MAX)
        return signal_error(ESRCH);
    result = Pkill(pid, sig);
    if (result < 0)
        return signal_error(result == -ENOENT ? ESRCH : -result);
    return 0;
}

int raise(int sig)
{
    int pid;

    if (!valid_signal(sig))
        return signal_error(EINVAL);
    pid = Pgetpid();
    return pid < 0 ? signal_error(-pid) : kill(pid, sig);
}
