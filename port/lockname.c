/* Human68k lock-file naming. GPL-3.0-or-later. */
#include "lockname.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t character_length(const unsigned char *p)
{
    if ((p[0] >= 0x81 && p[0] <= 0x9f) || (p[0] >= 0xe0 && p[0] <= 0xfc)) {
        unsigned b = p[1];
        if ((b >= 0x40 && b <= 0x7e) || (b >= 0x80 && b <= 0xfc)) return 2;
    }
    return 1;
}

char *x68_lock_name(const char *filename)
{
    const unsigned char *p = (const unsigned char *)filename, *name = p;
    uint64_t hash = UINT64_C(14695981039346656037);
    size_t directory;
    char *result;
    /* A CP932 trail byte can be a backslash or an ASCII letter. */
    for (; *p; p += character_length(p))
        if (*p == '/' || *p == '\\' || *p == ':') name = p + 1;
    directory = (size_t)(name - (const unsigned char *)filename);
    for (p = name; *p;) {
        size_t length = character_length(p), i;
        for (i = 0; i < length; i++) {
            unsigned byte = p[i];
            if (length == 1 && byte >= 'A' && byte <= 'Z') byte += 'a' - 'A';
            hash = (hash ^ byte) * UINT64_C(1099511628211);
        }
        p += length;
    }
    /* Seventeen ASCII bytes plus one three-byte extension, even for an
       original name that already occupies all eighteen basename bytes. */
    result = malloc(directory + 22);
    if (!result) return NULL;
    memcpy(result, filename, directory);
    snprintf(result + directory, 22, "N%08lX%08lX.LCK",
             (unsigned long)(uint32_t)(hash >> 32), (unsigned long)(uint32_t)hash);
    return result;
}
