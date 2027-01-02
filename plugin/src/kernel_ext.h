#pragma once

// Minimal kernel/XAM helpers backed by xenosworks/xsdk imports + verified
// dynamic xboxkrnl.exe ordinals. Zero Microsoft XDK dependency.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <xsdk/kernel.h>
#include <xsdk/plugin.h>

#include "plugin_crt.h"

typedef void     (*ExAcquireReadWriteLockExclusiveFn)(void* lock);
typedef void*    (*ExAllocatePoolFn)(uint32_t bytes);
typedef void     (*ExFreePoolFn)(void* ptr);
typedef void     (*ExReleaseReadWriteLockFn)(void* lock);
typedef void     (*HalReturnToFirmwareFn)(uint32_t routine);

struct MetroKernelProcs {
    ExAcquireReadWriteLockExclusiveFn ex_acquire_rw_exclusive;
    ExAllocatePoolFn                  ex_allocate_pool;
    ExFreePoolFn                      ex_free_pool;
    ExReleaseReadWriteLockFn          ex_release_rw;
    HalReturnToFirmwareFn             hal_return_to_firmware;
};

#ifdef __cplusplus
extern "C" {
#endif
extern MetroKernelProcs g_krnl;
#ifdef __cplusplus
}
#endif

inline bool InitKernelProcs() {
    HANDLE hKrnl = 0;
    if (XexGetModuleHandle("xboxkrnl.exe", &hKrnl) != 0 || hKrnl == 0) {
        return false;
    }
    void* p = 0;
    if (XexGetProcedureAddress(hKrnl, 0x007u, &p) == 0) g_krnl.ex_acquire_rw_exclusive = (ExAcquireReadWriteLockExclusiveFn)p;
    if (XexGetProcedureAddress(hKrnl, 0x009u, &p) == 0) g_krnl.ex_allocate_pool        = (ExAllocatePoolFn)p;
    if (XexGetProcedureAddress(hKrnl, 0x00Fu, &p) == 0) g_krnl.ex_free_pool            = (ExFreePoolFn)p;
    if (XexGetProcedureAddress(hKrnl, 0x016u, &p) == 0) g_krnl.ex_release_rw           = (ExReleaseReadWriteLockFn)p;
    if (XexGetProcedureAddress(hKrnl, 0x028u, &p) == 0) g_krnl.hal_return_to_firmware  = (HalReturnToFirmwareFn)p;
    return g_krnl.ex_allocate_pool != 0 && g_krnl.ex_free_pool != 0;
}

inline void* SysAlloc(size_t bytes) {
    if (bytes == 0 || !g_krnl.ex_allocate_pool) return 0;
    return g_krnl.ex_allocate_pool(static_cast<uint32_t>(bytes));
}

inline void SysFree(void* ptr) {
    if (ptr && g_krnl.ex_free_pool) g_krnl.ex_free_pool(ptr);
}

inline void PluginSleepMs(uint32_t ms) {
    int64_t interval = -static_cast<int64_t>(ms) * 10000LL;
    KeDelayExecutionThread(0, 0, &interval);
}

inline uint32_t PluginTickMs() {
    uint64_t t = 0;
    KeQuerySystemTime(&t);
    return static_cast<uint32_t>(t / 10000ULL);
}

inline void* ResolveXamProc(uint32_t ordinal) {
    HANDLE hXam = 0;
    if (XexGetModuleHandle("xam.xex", &hXam) != 0 || hXam == 0) {
        return 0;
    }
    void* proc = 0;
    if (XexGetProcedureAddress(hXam, ordinal, &proc) != 0) {
        return 0;
    }
    return proc;
}
