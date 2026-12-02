/* Human68k CP932 byte ranges. GPL-3.0-or-later. */
#ifndef X68_CP932_H
#define X68_CP932_H

static inline int sjis_lead(unsigned c)
{
    return (c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xfc);
}

static inline int sjis_trail(unsigned c)
{
    return (c >= 0x40 && c <= 0x7e) || (c >= 0x80 && c <= 0xfc);
}

#endif
