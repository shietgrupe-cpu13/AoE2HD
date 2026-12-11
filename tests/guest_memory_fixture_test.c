#include "aoe2hd/recomp/x86_state.h"

#include <stdint.h>
#include <stdio.h>

int main(void) {
    uint8_t memory[32] = {0};
    recomp_mem_write8(memory, 1, 0xA5u);
    recomp_mem_write16(memory, 3, 0xBEEFu);
    recomp_mem_write32(memory, 7, 0x89ABCDEFu);
    recomp_mem_write64(memory, 13, UINT64_C(0x0123456789ABCDEF));
    if (recomp_mem_read8(memory, 1) != 0xA5u ||
        recomp_mem_read16(memory, 3) != 0xBEEFu ||
        recomp_mem_read32(memory, 7) != 0x89ABCDEFu ||
        recomp_mem_read64(memory, 13) != UINT64_C(0x0123456789ABCDEF) ||
        recomp_mem_ptr(memory, 5) != memory + 5) {
        fprintf(stderr, "guest memory accessor fixture failed\n");
        return 1;
    }
    puts("guest memory fixture: PASS");
    return 0;
}
