#define _GNU_SOURCE
#include "aoe2hd/recomp/guest_address_space.h"
#include "aoe2hd/recomp/x86_state.h"

#include <errno.h>
#include <limits.h>
#include <sys/mman.h>
#include <unistd.h>

#define GUEST_SIZE (UINT64_C(1) << 32)

// Eendor-generated functions access the active guest mapping through this
// process-wide base. The runtime currently supports one guest image at a time.
uint8_t *recomp_mem_base = NULL;

static int page_range(const aoe_guest_address_space *space, uint64_t offset,
                      uint64_t size, uint64_t *start, uint64_t *length) {
    if (!space || !space->base || !space->page_size || size == 0 ||
        offset >= GUEST_SIZE || size > GUEST_SIZE - offset) {
        errno = EINVAL;
        return -1;
    }
    const uint64_t page = space->page_size;
    *start = offset - offset % page;
    const uint64_t end = offset + size;
    const uint64_t rounded_end = end > GUEST_SIZE - (page - 1)
                                     ? GUEST_SIZE
                                     : ((end + page - 1) / page) * page;
    *length = rounded_end - *start;
    return 0;
}

int aoe_guest_reserve(aoe_guest_address_space *space) {
    if (!space) { errno = EINVAL; return -1; }
    if (space->base || recomp_mem_base) { errno = EBUSY; return -1; }
    space->base = NULL;
    long page = sysconf(_SC_PAGESIZE);
    if (page <= 0) { errno = EINVAL; return -1; }
    space->page_size = (size_t)page;
    void *base = mmap(NULL, (size_t)GUEST_SIZE, PROT_NONE,
                      MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (base == MAP_FAILED) { space->page_size = 0; return -1; }
    space->base = (uint8_t *)base;
    recomp_mem_base = space->base;
    return 0;
}

int aoe_guest_commit(aoe_guest_address_space *space, uint64_t offset,
                     uint64_t size, int protection) {
    uint64_t start, length;
    if (page_range(space, offset, size, &start, &length) != 0) return -1;
    void *address = space->base + start;
    void *mapped = mmap(address, (size_t)length, protection,
                        MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    if (mapped == MAP_FAILED) return -1;
    if (mapped != address) { errno = EFAULT; return -1; }
    return 0;
}

int aoe_guest_protect(aoe_guest_address_space *space, uint64_t offset,
                      uint64_t size, int protection) {
    uint64_t start, length;
    if (page_range(space, offset, size, &start, &length) != 0) return -1;
    return mprotect(space->base + start, (size_t)length, protection);
}

int aoe_guest_decommit(aoe_guest_address_space *space, uint64_t offset,
                       uint64_t size) {
    uint64_t start, length;
    if (page_range(space, offset, size, &start, &length) != 0) return -1;
    void *address = space->base + start;
    void *mapped = mmap(address, (size_t)length, PROT_NONE,
                        MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED | MAP_NORESERVE,
                        -1, 0);
    if (mapped == MAP_FAILED) return -1;
    if (mapped != address) { errno = EFAULT; return -1; }
    return 0;
}

void aoe_guest_release(aoe_guest_address_space *space) {
    if (!space) return;
    if (space->base) munmap(space->base, (size_t)GUEST_SIZE);
    if (recomp_mem_base == space->base) recomp_mem_base = NULL;
    space->base = NULL;
    space->page_size = 0;
}
