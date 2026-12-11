#ifndef _MINT_CMPT_H
#define _MINT_CMPT_H

#include <mint/dossearch.h>
#include <mint/native_fd.h>
#include <mint/poll.h>

__BEGIN_DECLS

struct xattr;
long cmpt_dopendir(const char *, short);
/* Private variants open a close-on-fork backing descriptor for emulators
 * whose staged child starts a fresh directory or search registry. */
long cmpt_dopendir_private(const char *, short);
long cmpt_dreaddir(short, long, void *);
long cmpt_dxreaddir(short, long, void *, struct xattr *, long *);
long cmpt_drewinddir(long);
long cmpt_dclosedir(long);

/* Supply the valid native basepage of the program whose DTA is selected. */
_DTA *cmpt_fgetdta(const BASEPAGE *basepage);
void cmpt_fsetdta(BASEPAGE *basepage, _DTA *dta);

/* The caller owns a zero-initialized cursor for each DTA. Pass a native
 * result buffer, which may be marshaled back to an emulated guest. */
long cmpt_fsfirst(mint_dos_search *search, _DTA *dta,
                  const char *path, short attributes);
long cmpt_fsfirst_private(mint_dos_search *, _DTA *, const char *, short);
long cmpt_fsnext(mint_dos_search *search, _DTA *dta);
long cmpt_search_close(mint_dos_search *search);

/* Zero-initialize one set per guest image. Fsfirst associates a new search
 * with the selected DTA. Copies of its reserved bytes select the same live
 * cursor for Fsnext. Search slots and their backing descriptors are private. */
typedef struct {
    struct {
        _DTA *dta;
        struct {
            uint32_t generation;
            gemdos_fd_t fd;
            short attributes;
            char pattern[11];
            unsigned char busy;
        } saved;
    } slots[8];
    unsigned char order[8], used, lock;
} cmpt_search_set;

long cmpt_dta_first(cmpt_search_set *, _DTA *, const char *, short);
long cmpt_dta_first_private(cmpt_search_set *, _DTA *, const char *, short);
long cmpt_dta_next(cmpt_search_set *, _DTA *);

long cmpt_fpoll(POLLFD *fds, uint32_t nfds, int32_t timeout_ms);
long cmpt_fselect(uint16_t timeout_ms, void *read_mask,
                  void *write_mask, void *except_mask);

__END_DECLS
#endif
