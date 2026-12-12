// Extra kernel32 imports for the pinned Win32 guest ABI.
#include "win32_abi.h"
#include <limits.h>
#include <time.h>

WIN32_IMPORT(kernel32, MulDiv) {
    const int64_t p = (int64_t)(int32_t)ARG32(0) * (int32_t)ARG32(1);
    const int64_t d = (int32_t)ARG32(2);
    int64_t result = -1;
    if (d) {
        const int64_t magnitude = d < 0 ? -d : d;
        result = ((p < 0 ? -p : p) + magnitude / 2) / magnitude;
        if ((p < 0) != (d < 0)) result = -result;
        if (result > INT32_MAX || result < INT32_MIN) result = -1;
    }
    return_stdcall(cpu, (uint32_t)result, 3);
}

WIN32_IMPORT(kernel32, CompareFileTime) {
    const uint64_t a = recomp_read64(ARG32(0));
    const uint64_t b = recomp_read64(ARG32(1));
    return_stdcall(cpu, (a > b) - (a < b), 2);
}

WIN32_IMPORT(kernel32, GetSystemTime) {
    const uint32_t out = ARG32(0);
    struct timespec now;
    struct tm utc;
    if (clock_gettime(CLOCK_REALTIME, &now) != 0 || !gmtime_r(&now.tv_sec, &utc))
        __builtin_trap(); // The void API cannot signal a failed clock read.
    const uint16_t fields[] = {
        utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_wday, utc.tm_mday,
        utc.tm_hour, utc.tm_min, utc.tm_sec, now.tv_nsec / 1000000
    };
    __builtin_memcpy(recomp_ptr(out), fields, sizeof fields);
    return_stdcall_void(cpu, 1);
}

WIN32_IMPORT(kernel32, GetTickCount64) {
    struct timespec ts;
    if (clock_gettime(CLOCK_BOOTTIME, &ts) != 0) __builtin_trap();
    const uint64_t ms = (uint64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
    return_stdcall64(cpu, ms, 0);
}
