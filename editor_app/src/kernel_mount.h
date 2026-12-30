#pragma once

#include <xtl.h>
#include <stdio.h>
#include <stdarg.h>

extern "C" {

typedef struct _ED_STRING {
    USHORT Length;
    USHORT MaximumLength;
    PCHAR  Buffer;
} ED_STRING, *PED_STRING;

VOID RtlInitAnsiString(PED_STRING DestinationString, const char* SourceString);
LONG ObCreateSymbolicLink(PED_STRING SymbolicLinkName, PED_STRING DeviceName);
LONG ObDeleteSymbolicLink(PED_STRING SymbolicLinkName);
ULONG DbgPrint(const char* Format, ...);

}  // extern "C"

inline void EditorMountDrive(const char* drive_name, const char* target_device) {
    char usr_link[64];
    char sys_link[64];
    _snprintf(usr_link, sizeof(usr_link) - 1, "\\??\\%s", drive_name);
    usr_link[sizeof(usr_link) - 1] = '\0';
    _snprintf(sys_link, sizeof(sys_link) - 1, "\\System??\\%s", drive_name);
    sys_link[sizeof(sys_link) - 1] = '\0';

    ED_STRING dev, lnk;
    RtlInitAnsiString(&dev, target_device);

    RtlInitAnsiString(&lnk, usr_link);
    ObDeleteSymbolicLink(&lnk);
    ObCreateSymbolicLink(&lnk, &dev);

    RtlInitAnsiString(&lnk, sys_link);
    ObDeleteSymbolicLink(&lnk);
    ObCreateSymbolicLink(&lnk, &dev);
}

inline void EditorMountAll() {
    EditorMountDrive("metro360:", "\\Device\\Harddisk0\\Partition1\\Plugins\\metro360");
    EditorMountDrive("hdd1:", "\\Device\\Harddisk0\\Partition1");
    EditorMountDrive("usb0:", "\\Device\\Mass0");
}

inline void EditorLog(const char* fmt, ...) {
    char msg[440];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(msg, sizeof(msg) - 1, fmt, ap);
    va_end(ap);
    msg[sizeof(msg) - 1] = '\0';

    DbgPrint("[MetroEditor] %s\n", msg);

    char line[500];
    int len = _snprintf(line, sizeof(line) - 1, "[%lu] %s\r\n", GetTickCount(), msg);
    if (len < 0) len = static_cast<int>(sizeof(line) - 1);
    line[sizeof(line) - 1] = '\0';

    HANDLE h = CreateFileA("metro360:\\editor.log", GENERIC_WRITE, FILE_SHARE_READ, NULL,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        SetFilePointer(h, 0, NULL, FILE_END);
        DWORD written = 0;
        WriteFile(h, line, static_cast<DWORD>(len), &written, NULL);
        FlushFileBuffers(h);
        CloseHandle(h);
    }
}
