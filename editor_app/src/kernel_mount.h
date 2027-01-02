#pragma once

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <xsdk/kernel.h>

inline uint32_t EditorTickMs() {
    uint64_t t = 0;
    KeQuerySystemTime(&t);
    return static_cast<uint32_t>(t / 10000ULL);
}

inline ANSI_STRING EditorMakeAnsi(const char* s) {
    uint16_t len = s ? static_cast<uint16_t>(strlen(s)) : 0;
    ANSI_STRING as;
    as.length = len;
    as.maximum_length = static_cast<uint16_t>(len + 1);
    as.pointer = s;
    return as;
}

inline void EditorMountDrive(const char* drive_name, const char* target_device) {
    char usr_link[64];
    char sys_link[64];
    snprintf(usr_link, sizeof(usr_link), "\\??\\%s", drive_name);
    snprintf(sys_link, sizeof(sys_link), "\\System??\\%s", drive_name);

    ANSI_STRING dev  = EditorMakeAnsi(target_device);
    ANSI_STRING ulnk = EditorMakeAnsi(usr_link);
    ObDeleteSymbolicLink(&ulnk);
    ObCreateSymbolicLink(&ulnk, &dev);

    ANSI_STRING slnk = EditorMakeAnsi(sys_link);
    ObDeleteSymbolicLink(&slnk);
    ObCreateSymbolicLink(&slnk, &dev);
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
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    msg[sizeof(msg) - 1] = '\0';

    DbgPrint("[MetroEditor] %s\n", msg);

    FILE* fp = fopen("metro360:/editor.log", "ab");
    if (fp) {
        fprintf(fp, "[%u] %s\r\n", EditorTickMs(), msg);
        fflush(fp);
        fclose(fp);
    }
}
