/*
 * exit.c
 *
 *  Created on: 31.05.2013
 *      Author: mfro
 */

#include <stdlib.h>
#include <stdio.h>
#include <mint/osbind.h>
#include <mint/mintbind.h>
#include "lib.h"
#ifdef __PTLIBC_NATIVE_THREADS
void __ptos_run_tls_destructors(void);
#endif

ExitFn *_at_exit = NULL;
int _num_at_exit = 0;
#ifdef __ELF__
ExitFn __libc_rtld_fini;
#endif

static void run_exit_handlers(void)
{
    /* Pop before invoking: recursive exit cannot execute a callback twice.
     * Keep the allocation base intact if a callback registers another one. */
    while (_num_at_exit) {
        ExitFn function = _at_exit[--_num_at_exit];
        function();
    }
}

void exit(int status)
{
    long result;
    ExitFn *functions;
#ifdef __PTLIBC_NATIVE_THREADS
    __ptos_run_tls_destructors();
#endif
    run_exit_handlers();
#ifdef __ELF__
    if (__libc_rtld_fini) {
        ExitFn fini = __libc_rtld_fini;
        __libc_rtld_fini = NULL;
        fini();
        run_exit_handlers();
    }
#endif

    functions = _at_exit;
    _at_exit = NULL;
    free(functions); /* CLONE_VM peers may keep the address space alive. */

    result = Ptermgrp(status);
    if (result == -32L || result == -25L)
        (void)Pterm(status);

    /* Successful termination never returns. An unexpected kernel response
     * (including a returning legacy Pterm) must not return from exit or claim
     * group termination succeeded. Fail stopped, yielding cooperatively. */
    for (;;)
        (void)Syield();
}
