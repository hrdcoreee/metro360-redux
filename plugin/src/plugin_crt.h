#ifndef METRO360_PLUGIN_CRT_H
#define METRO360_PLUGIN_CRT_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint16_t XWCHAR;

void*         memcpy(void* dst, const void* src, size_t n);
void*         memmove(void* dst, const void* src, size_t n);
void*         memset(void* dst, int c, size_t n);
int           memcmp(const void* a, const void* b, size_t n);

size_t        strlen(const char* s);
int           strcmp(const char* a, const char* b);
int           strncmp(const char* a, const char* b, size_t n);
char*         strchr(const char* s, int c);
char*         strrchr(const char* s, int c);
char*         strstr(const char* haystack, const char* needle);
unsigned long strtoul(const char* nptr, char** endptr, int base);

int           PluginStricmp(const char* a, const char* b);
int           PluginStrnicmp(const char* a, const char* b, size_t n);
int           PluginSnprintf(char* buf, size_t cap, const char* fmt, ...);

size_t        XWcsLen(const XWCHAR* s);
void          XWcsCpy(XWCHAR* dst, size_t cap, const XWCHAR* src);
void          XWcsCpyAscii(XWCHAR* dst, size_t cap, const char* ascii);

size_t        Utf8ToUtf16(const char* utf8, XWCHAR* out, size_t out_cap);
size_t        Utf16ToUtf8(const XWCHAR* utf16, size_t in_chars, char* out, size_t out_cap);

// Parses "<name> <ulong>" from line without sscanf.
bool          ParseNameAndUlong(const char* s, char* out_name, size_t name_cap, uint32_t* out_val);
// Parses 1 or 2 whitespace-separated tokens from line without sscanf.
int           ParseTwoTokens(const char* s, char* tok1, size_t cap1, char* tok2, size_t cap2);

#ifdef __cplusplus
}
#endif

#endif
