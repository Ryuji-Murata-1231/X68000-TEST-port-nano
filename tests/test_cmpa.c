/* CMPA always compares 32 bits, including when its source is a word. */
#include <stdint.h>
#include <stdio.h>

static unsigned expected(uint32_t dest, uint32_t src)
{
    uint32_t result = dest - src;
    return 16 | (result == 0 ? 4 : 0) | (result >> 31 ? 8 : 0) |
           (((dest ^ src) & (dest ^ result)) >> 31 ? 2 : 0) |
           (src > dest ? 1 : 0);
}

int main(void)
{
    const uint32_t values[] = {
        0, 1, 0xffff, 0x10000, 0xd0000, 0xffff0000,
        0x7fffffff, 0x80000000, 0xffffffff
    };
    unsigned checks = 0;
    for (unsigned d = 0; d < sizeof(values)/sizeof(*values); d++)
        for (unsigned s = 0; s < sizeof(values)/sizeof(*values); s++) {
            unsigned short flags;
            uint32_t dest = values[d], src = values[s];
            __asm__ volatile(
                "move.l %1,%%a0\n\tmove.w #16,%%ccr\n\t"
                "cmpa.w %2,%%a0\n\tmove.w %%sr,%0"
                : "=d"(flags) : "d"(dest), "d"(src) : "a0", "cc");
            unsigned want = expected(dest, (uint32_t)(int32_t)(int16_t)src);
            if ((flags & 31) != want) {
                printf("FAIL CMPA.W dest=%08lx src=%08lx flags=%x expected=%x\n",
                       (unsigned long)dest, (unsigned long)src, flags & 31, want);
                return 1;
            }
            checks++;
            __asm__ volatile(
                "move.l %1,%%a0\n\tmove.w #16,%%ccr\n\t"
                "cmpa.l %2,%%a0\n\tmove.w %%sr,%0"
                : "=d"(flags) : "d"(dest), "d"(src) : "a0", "cc");
            if ((flags & 31) != expected(dest, src)) return 2;
            checks++;
        }
    printf("PASS CMPA flags: %u cases\n", checks);
    return 0;
}
