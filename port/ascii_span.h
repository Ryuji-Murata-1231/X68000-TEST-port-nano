/* Width of a printable ASCII prefix within a known readable span.
   GPL-3.0-or-later. */
#ifndef X68_ASCII_SPAN_H
#define X68_ASCII_SPAN_H
#include <stdint.h>
#include <string.h>

static inline size_t x68_ascii_prefix(const char *text, size_t length)
{
    const char *p = text;
    if (length < 16)
        return 0;
    if ((uintptr_t)p & 1) {
        if ((unsigned char)*p < 0x20 || (unsigned char)*p > 0x7e)
            return 0;
        p++;
        length--;
    }
    while (length >= 4) {
        uint32_t word;
        /* The 68000 can read a longword at any even address. memcpy avoids
           a type-aliasing violation when loading from a character array. */
        memcpy(&word, __builtin_assume_aligned(p, 2), sizeof(word));
        /* Reject high bytes, bytes below space, and DEL. For printable ASCII
           none of the four subtractions borrows or additions carries. */
        if ((word | (word - 0x20202020u) | (word + 0x01010101u)) & 0x80808080u)
            break;
        p += 4;
        length -= 4;
    }
    return (size_t)(p - text);
}
#endif
