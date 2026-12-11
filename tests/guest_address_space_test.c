#define _GNU_SOURCE
#include "aoe2hd/recomp/guest_address_space.h"
#include "aoe2hd/recomp/x86_state.h"

#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

static int faults_at(volatile uint8_t *address, int write_access) {
    pid_t child = fork();
    if (child < 0) return 0;
    if (child == 0) {
        const struct rlimit no_core = {0, 0};
        (void)setrlimit(RLIMIT_CORE, &no_core);
        if (write_access) *address = 1;
        else (void)*address;
        _exit(0);
    }
    int status = 0;
    if (waitpid(child, &status, 0) != child) return 0;
    return WIFSIGNALED(status) && (WTERMSIG(status) == SIGSEGV || WTERMSIG(status) == SIGBUS);
}

int main(void) {
    aoe_guest_address_space space = {0};
    if (aoe_guest_reserve(&space) != 0) { perror("reserve 4 GiB"); return 1; }
    const uint64_t offset = UINT64_C(0x10000000) + 3;
    if (aoe_guest_commit(&space, offset, 16, PROT_READ | PROT_WRITE) != 0) {
        perror("commit page"); aoe_guest_release(&space); return 1;
    }
    recomp_mem_write64(space.base, (uint32_t)offset,
                       UINT64_C(0x0123456789ABCDEF));
    if (recomp_mem_read64(space.base, (uint32_t)offset) != UINT64_C(0x0123456789ABCDEF)) {
        fputs("unaligned committed access mismatch\n", stderr);
        aoe_guest_release(&space); return 1;
    }
    const uint64_t page = offset - offset % space.page_size;
    if (aoe_guest_protect(&space, offset, 1, PROT_READ) != 0 ||
        !faults_at(space.base + offset, 1)) {
        fputs("read-only permission check failed\n", stderr);
        aoe_guest_release(&space); return 1;
    }
    if (aoe_guest_protect(&space, offset, 1, PROT_READ | PROT_WRITE) != 0 ||
        aoe_guest_decommit(&space, page, space.page_size) != 0 ||
        !faults_at(space.base + offset, 0)) {
        fputs("decommit / inaccessible-page check failed\n", stderr);
        aoe_guest_release(&space); return 1;
    }
    if (aoe_guest_commit(&space, UINT64_C(1) << 32, 1, PROT_READ) == 0 ||
        aoe_guest_commit(&space, UINT64_MAX - 1, 8, PROT_READ) == 0) {
        fputs("out-of-range guest range was accepted\n", stderr);
        aoe_guest_release(&space); return 1;
    }
    aoe_guest_release(&space);
    puts("4 GiB guest reservation, page permissions, unaligned access, and faults: PASS");
    return 0;
}
