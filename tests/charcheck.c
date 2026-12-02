#include "prototypes.h"
#include <stdio.h>
#include <string.h>

ssize_t tabsize = 8;
openfilestruct *openfile;

static int check_cursor_width(void)
{
    openfilestruct file = {0};
    linestruct line = {0};
    char storage[67];
    openfile = &file;
    file.current = &line;
    for (unsigned alignment = 0; alignment < 2; alignment++) {
        line.data = storage + alignment;
        for (unsigned at = 0; at < 64; at++) {
            static const unsigned char special[] = {' ', '~', '\t', 1, 0x7f, 0x93, 0xb1};
            for (size_t k = 0; k < sizeof(special); k++) {
                memset(line.data, 'a', 65);
                line.data[65] = '\0';
                line.data[at] = (char)special[k];
                for (file.current_x = 0; file.current_x <= 65; file.current_x++)
                    if (xplustabs() != wideness(line.data, file.current_x))
                        return 1;
            }
        }
    }
    openfile = NULL;
    return 0;
}

/* Use a forward walk as the oracle, including offsets inside a CP932 pair. */
static int check(const char *text)
{
    size_t bytes = strlen(text), at = 0, width = 0, characters = 0;
    if (step_left(text, 0) || wideness(text, 0)) return 1;
    while (at < bytes) {
        size_t start_col = width;
        size_t next = at + advance_over(text + at, &width);
        for (size_t pos = at + 1; pos <= next; pos++)
            if (step_left(text, pos) != at || wideness(text, pos) != width)
                return 1;
        for (size_t col = start_col; col < width; col++)
            if (actual_x(text, col) != at)
                return 1;
        at = next;
        characters++;
    }
    return breadth(text) != width || mbstrlen(text) != characters ||
           actual_x(text, width + 1) != bytes || wideness(text, bytes + 1) != width;
}

int main(void)
{
    if (check_cursor_width()) {
        puts("FAIL cursor width in an aligned or odd-address byte span");
        return 1;
    }
    const char japanese[] = "\x93\xfa\x96\x7b\x8c\xea" "A";
    if (mbstrlen(japanese) != 4 || char_length(japanese) != 2 ||
        step_left(japanese, 6) != 4 || check(japanese) || check(""))
        return 1;
    char sample[12] = {'\t',' ',0x01,0x7f};
    for (unsigned length = 0; length <= 5; length++) {
        memset(sample + 4, 0x81, length);
        for (unsigned byte = 1; byte <= 255; byte++) {
            sample[4 + length] = (char)byte;
            sample[5 + length] = '\t';
            sample[6 + length] = '\0';
            if (check(sample)) {
                printf("FAIL lead run=%u last byte=%02x\n", length, byte);
                return 1;
            }
        }
    }
    puts("PASS CP932 boundaries and screen columns (1530 mixed byte strings)");
    return 0;
}
