#pragma once

// Minimal kernel/XAM declarations backed by the user's XDK xboxkrnl.lib exports.
// Avoids any external xkelib dependency.

#include <xtl.h>

extern "C" {

typedef struct _METRO_STRING {
    USHORT Length;
    USHORT MaximumLength;
    PCHAR  Buffer;
} METRO_STRING, *PMETRO_STRING;

typedef struct _METRO_KRNL_VERSION {
    WORD Major;
    WORD Minor;
    WORD Build;
    WORD Qfe;
} METRO_KRNL_VERSION, *PMETRO_KRNL_VERSION;

extern PMETRO_KRNL_VERSION XboxKrnlVersion;

VOID RtlInitAnsiString(PMETRO_STRING DestinationString, const char* SourceString);
LONG ObCreateSymbolicLink(PMETRO_STRING SymbolicLinkName, PMETRO_STRING DeviceName);
LONG ObDeleteSymbolicLink(PMETRO_STRING SymbolicLinkName);

LONG ExCreateThread(
    PHANDLE ThreadHandle,
    DWORD   StackSize,
    LPDWORD ThreadId,
    VOID*   ApiThreadStartup,
    LPTHREAD_START_ROUTINE StartAddress,
    LPVOID  Parameter,
    DWORD   CreationFlags
);

LONG XexGetModuleHandle(const char* ModuleName, PHANDLE Hand);
LONG XexGetProcedureAddress(HANDLE Hand, DWORD Ordinal, PVOID Address);
BOOL MmIsAddressValid(PVOID Address);
ULONG DbgPrint(const char* Format, ...);
VOID HalReturnToFirmware(DWORD Routine);
VOID ExAcquireReadWriteLockExclusive(PVOID Lock);
VOID ExReleaseReadWriteLock(PVOID Lock);
PVOID ExAllocatePool(DWORD NumberOfBytes);
VOID  ExFreePool(PVOID P);

}  // extern "C"

inline void* SysAlloc(size_t bytes) {
    if (bytes == 0) return NULL;
    return ExAllocatePool(static_cast<DWORD>(bytes));
}

inline void SysFree(void* ptr) {
    if (ptr) ExFreePool(ptr);
}

inline PVOID ResolveXamProc(DWORD ordinal) {
    HANDLE hXam = NULL;
    if (XexGetModuleHandle("xam.xex", &hXam) != 0 || hXam == NULL) {
        return NULL;
    }
    PVOID proc = NULL;
    if (XexGetProcedureAddress(hXam, ordinal, &proc) != 0) {
        return NULL;
    }
    return proc;
}
