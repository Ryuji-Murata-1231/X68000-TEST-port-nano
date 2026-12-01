#include "lockname.h"
#include <assert.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void shape(const char *input, const char *directory)
{
    char *name = x68_lock_name(input);
    size_t prefix = strlen(directory), n;
    assert(name && !strncmp(name, directory, prefix));
    assert(strlen(name + prefix) == 21 && name[prefix] == 'N');
    for (n = prefix + 1; n < prefix + 17; n++)
        assert(isxdigit((unsigned char)name[n]));
    assert(!strcmp(name + prefix + 17, ".LCK"));
    free(name);
}

int main(void)
{
    char *a, *b;
    shape("sample.c", "");
    shape("A:/SRC/abcdefghijklmnopqr.cpp", "A:/SRC/");
    shape("A:\\SRC\\sample.c", "A:\\SRC\\");
    shape("./sample.c", "./");
    shape("A:/\x83\x5c/\x83\x5c.c", "A:/\x83\x5c/");
    shape("\x83\x5c.c", "");
    a=x68_lock_name("sample.c"); b=x68_lock_name("SAMPLE.C");
    assert(!strcmp(a,b)); free(a);free(b);
    a=x68_lock_name("a.c");b=x68_lock_name("a_c");
    assert(strcmp(a,b));free(a);free(b);
    a=x68_lock_name("a.c");b=x68_lock_name("a.h");
    assert(strcmp(a,b));free(a);free(b);
    /* A trail byte which looks like a lowercase ASCII letter is not folded. */
    a=x68_lock_name("\x83\x61.c");b=x68_lock_name("\x83\x41.c");
    assert(strcmp(a,b));free(a);free(b);
    puts("PASS lock names: 17.3, paths, long names, case aliases, extension collisions, CP932 boundaries");
    return 0;
}
