#include <mint/cmpt.h>
#include <errno.h>
#include <string.h>

/* Opaque, byte-copied to allow unaligned m68k DTAs. scope is only compared. */
struct search_ref {
    uintptr_t scope;
    uint32_t generation, slot;
};
typedef char search_ref_fits_dta[sizeof(struct search_ref) <= sizeof(((_DTA *)0)->dta_buf) ? 1 : -1];

/* Shared-VM guests can reinitialize a search set at the same address.
 * Private forks inherit the issued references even if the runtime record
 * moves. Keep the sequence with the library image, outside the reset set. */
static uint32_t last_generation;
static unsigned char sequence_lock;

static uint32_t new_generation(void)
{
    uint32_t generation = 0;
    while (__atomic_test_and_set(&sequence_lock, __ATOMIC_ACQUIRE)) {}
    if (last_generation != UINT32_MAX) generation = ++last_generation;
    __atomic_clear(&sequence_lock, __ATOMIC_RELEASE);
    return generation;
}

/* order[0..used) is a permutation of the initialized slots, newest first.
 * Only metadata is locked. Directory operations can block. */
static long run(cmpt_search_set *set, _DTA *dta, const char *path, short attr,
                long (*first)(mint_dos_search *, _DTA *, const char *, short))
{
    unsigned int pos, index;
    struct search_ref ref = {0};
    mint_dos_search cursor = {0};
    long result;
    if (!dta) return -EFAULT;
    if (!first) memcpy(&ref, dta->dta_buf, sizeof(ref));
    if (__atomic_test_and_set(&set->lock, __ATOMIC_ACQUIRE)) return -EACCES;
    if (first) {
        /* Fsfirst may receive an uninitialized DTA. Only its address matters. */
        for (pos = 0; pos < set->used; pos++)
            if (set->slots[set->order[pos]].dta == dta) break;
    } else {
        if (ref.scope != (uintptr_t)&last_generation || ref.slot >= set->used ||
            !set->slots[ref.slot].dta ||
            ref.generation != set->slots[ref.slot].saved.generation) {
            __atomic_clear(&set->lock, __ATOMIC_RELEASE);
            return -ENMFILES;
        }
        for (pos = 0; set->order[pos] != ref.slot; pos++) {}
    }
    if (pos == set->used) {
        if (pos < sizeof(set->order)) {
            set->order[pos] = pos;
            set->used++;
        } else {
            /* Prefer an exhausted search, otherwise evict the oldest idle one. */
            unsigned int candidate = pos;
            while (pos) {
                index = set->order[--pos];
                if (set->slots[index].saved.busy) continue;
                if (candidate == set->used) candidate = pos;
                if (!set->slots[index].dta) {
                    candidate = pos;
                    break;
                }
            }
            pos = candidate;
            if (pos == set->used) {
                __atomic_clear(&set->lock, __ATOMIC_RELEASE);
                return -EACCES;
            }
        }
    }
    index = set->order[pos];
    if (set->slots[index].saved.busy) {
        __atomic_clear(&set->lock, __ATOMIC_RELEASE);
        return -EACCES;
    }
    if (first && !(ref.generation = new_generation())) {
        __atomic_clear(&set->lock, __ATOMIC_RELEASE);
        return -ERANGE;
    }
    if (set->slots[index].dta) {
        cursor.active = 1;
        cursor.handle = set->slots[index].saved.fd;
        cursor.attributes = set->slots[index].saved.attributes;
        memcpy(cursor.pattern, set->slots[index].saved.pattern, sizeof(cursor.pattern));
    }
    set->slots[index].saved.busy = 1;
    if (first) {
        ref.scope = (uintptr_t)&last_generation;
        ref.slot = index;
        set->slots[index].saved.generation = ref.generation;
        set->slots[index].dta = dta;
    }
    while (pos) {
        set->order[pos] = set->order[pos - 1];
        pos--;
    }
    set->order[0] = index;
    __atomic_clear(&set->lock, __ATOMIC_RELEASE);
    result = first ? first(&cursor, dta, path, attr) :
                     cmpt_fsnext(&cursor, dta);
    if (first && !result) {
        memset(dta->dta_buf, 0, sizeof(dta->dta_buf));
        if (cursor.active) memcpy(dta->dta_buf, &ref, sizeof(ref));
    }
    while (__atomic_test_and_set(&set->lock, __ATOMIC_ACQUIRE)) {}
    if (!cursor.active) set->slots[index].dta = NULL;
    else if (first) {
        set->slots[index].saved.fd = cursor.handle;
        set->slots[index].saved.attributes = cursor.attributes;
        memcpy(set->slots[index].saved.pattern, cursor.pattern, sizeof(cursor.pattern));
    }
    set->slots[index].saved.busy = 0;
    __atomic_clear(&set->lock, __ATOMIC_RELEASE);
    return result;
}

long cmpt_dta_first(cmpt_search_set *set, _DTA *dta, const char *path, short attr)
{
    return run(set, dta, path, attr, cmpt_fsfirst);
}

long cmpt_dta_first_private(cmpt_search_set *set, _DTA *dta, const char *path, short attr)
{
    return run(set, dta, path, attr, cmpt_fsfirst_private);
}

long cmpt_dta_next(cmpt_search_set *set, _DTA *dta)
{
    return run(set, dta, 0, 0, 0);
}
