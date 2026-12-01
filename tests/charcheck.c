#include "prototypes.h"
#include <stdio.h>
ssize_t tabsize=8;
char *word_chars;
bool as_an_at;
int main(void)
{
    const char text[]="\x93\xfa\x96\x7b\x8c\xea" "A";
    printf("chars=%lu len0=%d len4=%d left7=%lu left6=%lu\n",
        (unsigned long)mbstrlen(text),char_length(text),char_length(text+4),
        (unsigned long)step_left(text,7),(unsigned long)step_left(text,6));
    return !(mbstrlen(text)==4 && char_length(text)==2 && step_left(text,7)==6 && step_left(text,6)==4);
}
