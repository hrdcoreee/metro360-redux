#pragma once

#include "plugin_crt.h"
#include <xsdk/kernel.h>

namespace metro360 {

static inline ANSI_STRING NtMakeAnsi(const char* s) {
    uint16_t len = s ? static_cast<uint16_t>(strlen(s)) : 0;
    ANSI_STRING as;
    as.length = len;
    as.maximum_length = static_cast<uint16_t>(len + 1);
    as.pointer = s;
    return as;
}

static inline OBJECT_ATTRIBUTES NtPathAttr(const char* path, ANSI_STRING* storage) {
    *storage = NtMakeAnsi(path);
    OBJECT_ATTRIBUTES oa;
    oa.root_directory = (path && path[0] == '\\') ? 0u : OB_DOS_DEVICES;
    oa.name = storage;
    oa.attributes = 0;
    return oa;
}

static inline HANDLE NtOpenRead(const char* path) {
    if (!path || !path[0]) return 0;
    ANSI_STRING as;
    OBJECT_ATTRIBUTES oa = NtPathAttr(path, &as);
    IO_STATUS_BLOCK ios;
    memset(&ios, 0, sizeof(ios));
    HANDLE h = 0;
    NTSTATUS st = NtCreateFile(&h, GENERIC_READ | SYNCHRONIZE, &oa, &ios, 0,
                               FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE);
    return NT_SUCCESS(st) ? h : 0;
}

static inline HANDLE NtOpenWriteCreate(const char* path) {
    if (!path || !path[0]) return 0;
    ANSI_STRING as;
    OBJECT_ATTRIBUTES oa = NtPathAttr(path, &as);
    IO_STATUS_BLOCK ios;
    memset(&ios, 0, sizeof(ios));
    HANDLE h = 0;
    NTSTATUS st = NtCreateFile(&h, GENERIC_WRITE | SYNCHRONIZE, &oa, &ios, 0,
                               FILE_ATTRIBUTE_NORMAL, 0,
                               FILE_OVERWRITE_IF, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE);
    return NT_SUCCESS(st) ? h : 0;
}

static inline HANDLE NtOpenWriteAppend(const char* path) {
    if (!path || !path[0]) return 0;
    ANSI_STRING as;
    OBJECT_ATTRIBUTES oa = NtPathAttr(path, &as);
    IO_STATUS_BLOCK ios;
    memset(&ios, 0, sizeof(ios));
    HANDLE h = 0;
    NTSTATUS st = NtCreateFile(&h, GENERIC_WRITE | SYNCHRONIZE, &oa, &ios, 0,
                               FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ,
                               FILE_OPEN_IF, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE);
    return NT_SUCCESS(st) ? h : 0;
}

static inline bool NtGetFileSize(HANDLE h, uint32_t* out_size) {
    if (!h || !out_size) return false;
    FILE_NETWORK_OPEN_INFORMATION info;
    memset(&info, 0, sizeof(info));
    IO_STATUS_BLOCK ios;
    memset(&ios, 0, sizeof(ios));
    NTSTATUS st = NtQueryInformationFile(h, &ios, &info, sizeof(info), FILE_NETWORK_OPEN_INFORMATION_CLASS);
    if (!NT_SUCCESS(st)) return false;
    if (info.end_of_file > 0xFFFFFFFFULL) return false;
    *out_size = static_cast<uint32_t>(info.end_of_file);
    return true;
}

static inline bool NtReadBytes(HANDLE h, void* buf, uint32_t len, uint32_t* out_read, const uint64_t* offset = 0) {
    if (!h) return false;
    IO_STATUS_BLOCK ios;
    memset(&ios, 0, sizeof(ios));
    NTSTATUS st = NtReadFile(h, 0, 0, 0, &ios, buf, len, offset);
    if (!NT_SUCCESS(st)) return false;
    if (out_read) *out_read = ios.information;
    return true;
}

static inline bool NtWriteBytes(HANDLE h, const void* buf, uint32_t len, uint32_t* out_written, const uint64_t* offset = 0) {
    if (!h) return false;
    IO_STATUS_BLOCK ios;
    memset(&ios, 0, sizeof(ios));
    NTSTATUS st = NtWriteFile(h, 0, 0, 0, &ios, buf, len, offset);
    if (!NT_SUCCESS(st)) return false;
    if (out_written) *out_written = ios.information;
    return true;
}

static inline bool NtAppendBytes(const char* path, const void* buf, uint32_t len) {
    HANDLE h = NtOpenWriteAppend(path);
    if (!h) return false;
    FILE_NETWORK_OPEN_INFORMATION info;
    memset(&info, 0, sizeof(info));
    IO_STATUS_BLOCK ios;
    memset(&ios, 0, sizeof(ios));
    NTSTATUS st = NtQueryInformationFile(h, &ios, &info, sizeof(info), FILE_NETWORK_OPEN_INFORMATION_CLASS);
    bool ok = false;
    if (NT_SUCCESS(st)) {
        uint32_t wrote = 0;
        ok = NtWriteBytes(h, buf, len, &wrote, &info.end_of_file) && (wrote == len);
    }
    NtFlushBuffersFile(h, &ios);
    NtClose(h);
    return ok;
}

static inline bool NtFileExists(const char* path) {
    if (!path || !path[0]) return false;
    ANSI_STRING as;
    OBJECT_ATTRIBUTES oa = NtPathAttr(path, &as);
    IO_STATUS_BLOCK ios;
    memset(&ios, 0, sizeof(ios));
    HANDLE h = 0;
    NTSTATUS st = NtCreateFile(&h, GENERIC_READ | SYNCHRONIZE, &oa, &ios, 0,
                               FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE);
    if (!NT_SUCCESS(st)) return false;
    NtClose(h);
    return true;
}

static inline bool NtDeleteFile(const char* path) {
    if (!path || !path[0]) return false;
    ANSI_STRING as;
    OBJECT_ATTRIBUTES oa = NtPathAttr(path, &as);
    IO_STATUS_BLOCK ios;
    memset(&ios, 0, sizeof(ios));
    HANDLE h = 0;
    NTSTATUS st = NtCreateFile(&h, DELETE | SYNCHRONIZE, &oa, &ios, 0,
                               FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE);
    if (!NT_SUCCESS(st)) return false;
    FILE_DISPOSITION_INFORMATION disp;
    disp.delete_file = 1;
    st = NtSetInformationFile(h, &ios, &disp, sizeof(disp), FILE_DISPOSITION_INFORMATION_CLASS);
    NtClose(h);
    return NT_SUCCESS(st);
}

static inline bool NtRenameFile(const char* src_path, const char* dst_path) {
    if (!src_path || !dst_path) return false;
    ANSI_STRING as;
    OBJECT_ATTRIBUTES oa = NtPathAttr(src_path, &as);
    IO_STATUS_BLOCK ios;
    memset(&ios, 0, sizeof(ios));
    HANDLE h = 0;
    NTSTATUS st = NtCreateFile(&h, DELETE | GENERIC_WRITE | SYNCHRONIZE, &oa, &ios, 0,
                               FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ,
                               FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE);
    if (!NT_SUCCESS(st)) return false;
    FILE_RENAME_INFORMATION ri;
    ri.replace_if_exists = 1;
    ri.root_directory = (dst_path[0] == '\\') ? 0u : OB_DOS_DEVICES;
    ri.name = NtMakeAnsi(dst_path);
    st = NtSetInformationFile(h, &ios, &ri, sizeof(ri), FILE_RENAME_INFORMATION_CLASS);
    NtClose(h);
    return NT_SUCCESS(st);
}

static inline bool NtCreateDir(const char* path) {
    if (!path || !path[0]) return false;
    ANSI_STRING as;
    OBJECT_ATTRIBUTES oa = NtPathAttr(path, &as);
    IO_STATUS_BLOCK ios;
    memset(&ios, 0, sizeof(ios));
    HANDLE h = 0;
    NTSTATUS st = NtCreateFile(&h, GENERIC_READ | SYNCHRONIZE, &oa, &ios, 0,
                               FILE_ATTRIBUTE_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               FILE_OPEN_IF, FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT);
    if (!NT_SUCCESS(st)) return false;
    NtClose(h);
    return true;
}

static inline bool NtWriteAtomic(const char* path, const void* data, uint32_t size) {
    char tmp[200];
    PluginSnprintf(tmp, sizeof(tmp), "%s.tmp", path);
    HANDLE h = NtOpenWriteCreate(tmp);
    if (!h) return false;
    uint32_t wrote = 0;
    bool ok = NtWriteBytes(h, data, size, &wrote) && (wrote == size);
    if (ok) {
        IO_STATUS_BLOCK ios;
        memset(&ios, 0, sizeof(ios));
        NtFlushBuffersFile(h, &ios);
    }
    NtClose(h);
    if (!ok) {
        NtDeleteFile(tmp);
        return false;
    }
    NtDeleteFile(path);
    if (!NtRenameFile(tmp, path)) {
        NtDeleteFile(tmp);
        return false;
    }
    return true;
}

struct NtDirEntry {
    char     name[260];
    uint32_t attributes;
    uint64_t size;
};

struct NtDirIter {
    HANDLE   handle;
    bool     restart;
    uint32_t next_offset;
    uint64_t buffer[(sizeof(FILE_DIRECTORY_INFORMATION) + 264 + 7) / 8];
};

static inline bool NtDirOpen(NtDirIter* it, const char* dir_path) {
    memset(it, 0, sizeof(*it));
    if (!dir_path || !dir_path[0]) return false;
    char norm[260];
    size_t len = strlen(dir_path);
    if (len >= sizeof(norm) - 2) return false;
    memcpy(norm, dir_path, len);
    norm[len] = '\0';
    // Strip trailing '\*' if caller passed wildcard pattern.
    if (len >= 2 && norm[len - 2] == '\\' && norm[len - 1] == '*') {
        norm[len - 2] = '\0';
        len -= 2;
    }
    if (len > 0 && norm[len - 1] == ':' && len + 1 < sizeof(norm)) {
        norm[len++] = '\\';
        norm[len] = '\0';
    }
    ANSI_STRING as;
    OBJECT_ATTRIBUTES oa = NtPathAttr(norm, &as);
    IO_STATUS_BLOCK ios;
    memset(&ios, 0, sizeof(ios));
    HANDLE h = 0;
    NTSTATUS st = NtCreateFile(&h, GENERIC_READ | SYNCHRONIZE, &oa, &ios, 0,
                               FILE_ATTRIBUTE_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               FILE_OPEN, FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT);
    if (!NT_SUCCESS(st)) return false;
    it->handle = h;
    it->restart = true;
    it->next_offset = 0xFFFFFFFFu;
    return true;
}

static inline bool NtDirNext(NtDirIter* it, NtDirEntry* out_entry) {
    if (!it || !it->handle || !out_entry) return false;
    for (;;) {
        if (it->next_offset == 0xFFFFFFFFu) {
            static const ANSI_STRING kAll = { 1, 2, "*" };
            memset(it->buffer, 0, sizeof(it->buffer));
            IO_STATUS_BLOCK ios;
            memset(&ios, 0, sizeof(ios));
            NTSTATUS st = NtQueryDirectoryFile(
                it->handle, 0, 0, 0, &ios,
                reinterpret_cast<FILE_DIRECTORY_INFORMATION*>(it->buffer),
                sizeof(it->buffer),
                it->restart ? &kAll : 0,
                it->restart ? 1u : 0u);
            it->restart = false;
            if (!NT_SUCCESS(st)) return false;
            it->next_offset = 0;
        }
        const FILE_DIRECTORY_INFORMATION* fi = reinterpret_cast<const FILE_DIRECTORY_INFORMATION*>(
            reinterpret_cast<const uint8_t*>(it->buffer) + it->next_offset);
        uint32_t next_off = fi->next_entry_offset;
        it->next_offset = (next_off == 0) ? 0xFFFFFFFFu : (it->next_offset + next_off);
        uint32_t nlen = fi->file_name_length;
        if (nlen >= sizeof(out_entry->name)) nlen = sizeof(out_entry->name) - 1;
        memcpy(out_entry->name, fi->file_name, nlen);
        out_entry->name[nlen] = '\0';
        out_entry->attributes = fi->attributes;
        out_entry->size = fi->end_of_file;
        if (strcmp(out_entry->name, ".") == 0 || strcmp(out_entry->name, "..") == 0) continue;
        return true;
    }
}

static inline void NtDirClose(NtDirIter* it) {
    if (it && it->handle) {
        NtClose(it->handle);
        it->handle = 0;
    }
}

}  // namespace metro360
