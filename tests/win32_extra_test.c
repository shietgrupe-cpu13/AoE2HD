#include "win32_abi.h"
#include <assert.h>
#include <time.h>
#include <string.h>

static uint8_t memory[512];
uint8_t *recomp_mem_base = memory;
bool recomp_trace_imports = false;
uint32_t recomp_import_enter(const char *name, const Cpu *cpu) { return 0; }
void recomp_import_leave(uint32_t seq, uint32_t result) {}
void imp_kernel32__MulDiv(Cpu *);
void imp_kernel32__GetSystemTime(Cpu *);
void imp_kernel32__GetTickCount64(Cpu *);
void imp_kernel32__CompareFileTime(Cpu *);

static Cpu call(void (*fn)(Cpu *), int argc, uint32_t a, uint32_t b, uint32_t c) {
    Cpu cpu = {.esp=33, .ebx=777};
    recomp_write32(33, 1234);
    recomp_write32(37, a);
    recomp_write32(41, b);
    recomp_write32(45, c);
    fn(&cpu);
    assert(cpu.esp == 37 + argc * 4 && cpu.ebx == 777 && recomp_read32(33) == 1234);
    return cpu;
}

int main(void) {
    const int cases[][4] = {
        {3,1,2,2}, {-3,1,2,-2}, {3,1,-2,-2}, {-3,1,-2,2}, {1,1,3,0},
        {5,1,0,-1}, {INT32_MAX,2,1,-1}, {INT32_MIN,1,-1,-1},
        {INT32_MAX,INT32_MAX,INT32_MAX,INT32_MAX}, {INT32_MIN,1,INT32_MIN,1}
    };
    for (unsigned i=0; i<sizeof cases/sizeof cases[0]; i++) {
        const int *v=cases[i];
        assert((int32_t)call(imp_kernel32__MulDiv,3,v[0],v[1],v[2]).eax == v[3]);
    }
    recomp_write64(101, UINT64_MAX);
    recomp_write64(113, 1);
    assert(call(imp_kernel32__CompareFileTime,2,101,113,0).eax == 1);
    assert(call(imp_kernel32__CompareFileTime,2,113,101,0).eax == UINT32_MAX);
    assert(call(imp_kernel32__CompareFileTime,2,101,101,0).eax == 0);
    memset(memory+200,0xaa,18);
    time_t before=time(NULL);
    call(imp_kernel32__GetSystemTime,1,201,0,0);
    time_t after=time(NULL);
    struct tm t = {.tm_year=recomp_read16(201)-1900,.tm_mon=recomp_read16(203)-1,
        .tm_mday=recomp_read16(207),.tm_hour=recomp_read16(209),
        .tm_min=recomp_read16(211),.tm_sec=recomp_read16(213)};
    time_t stamp=timegm(&t);
    assert(before <= stamp && stamp <= after && t.tm_wday == recomp_read16(205));
    assert(recomp_read16(215) < 1000 && memory[200]==0xaa && memory[217]==0xaa);
    struct timespec start,end;
    clock_gettime(CLOCK_BOOTTIME,&start);
    Cpu cpu=call(imp_kernel32__GetTickCount64,0,0,0,0);
    clock_gettime(CLOCK_BOOTTIME,&end);
    uint64_t ms=((uint64_t)cpu.edx<<32)|cpu.eax;
    assert(ms >= start.tv_sec*1000ULL && ms < (end.tv_sec+1)*1000ULL);
    return 0;
}
