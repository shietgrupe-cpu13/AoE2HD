// POSIX implementation of Eendor's sparse 32-bit guest address space.
// MIT-derived design; see LICENSES/Battle-Realms-Recomp-MIT.txt.
#ifndef AOE2HD_GUEST_ADDRESS_SPACE_H
#define AOE2HD_GUEST_ADDRESS_SPACE_H

#include <stddef.h>
#include <stdint.h>

typedef struct aoe_guest_address_space {
    uint8_t *base;
    size_t page_size;
} aoe_guest_address_space;

// The Eendor ABI exposes one process-wide recomp_mem_base. Zero-initialize
// the structure before use; only one guest address space may be active.
// Reserves exactly 4 GiB as inaccessible virtual memory. The reservation is
// sparse: physical pages are allocated only by commit().
int aoe_guest_reserve(aoe_guest_address_space *space);
// Commit/protect/decommit accept byte ranges and round them out to host pages.
// Protection uses PROT_* values. All ranges must remain within [0, 4 GiB).
int aoe_guest_commit(aoe_guest_address_space *space, uint64_t offset,
                     uint64_t size, int protection);
int aoe_guest_protect(aoe_guest_address_space *space, uint64_t offset,
                      uint64_t size, int protection);
int aoe_guest_decommit(aoe_guest_address_space *space, uint64_t offset,
                       uint64_t size);
void aoe_guest_release(aoe_guest_address_space *space);

#endif
