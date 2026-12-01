/* Human68k/XM6 integration test. Requires a fresh, isolated A:/HISTHOME
 * and A:/HCONF.X. Uses its own HOME and never changes the caller's cwd. */
#include <x68k/dos.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int write_file(const char *name, const char *data)
{
    FILE *file = fopen(name, "wb");
    if (!file) return 0;
    if (fputs(data, file) < 0) { fclose(file); return 0; }
    return fclose(file) == 0;
}

static int matches(const char *name, const char *expected)
{
    char buffer[1024];
    FILE *file = fopen(name, "rb");
    size_t length;
    if (!file) return 0;
    length = fread(buffer, 1, sizeof(buffer), file);
    fclose(file);
    return length == strlen(expected) && !memcmp(buffer, expected, length);
}

int main(void)
{
    static union { uint32_t align; char bytes[1024]; } env;
    static const char variables[] = "NANO_KEYFILE=A:/HKEY.BIN\0LANG=C\0"
        "HOME=A:/HISTHOME/\0XDG_DATA_HOME=A:/HXDGHOME\0";
    static const char *keys[] = {"\006needle\r\030", "\006\020\r!\017\r\030",
                                "\016\030", "!\017\r\030"};
    static const char *labels[] = {"create HOME/etc/nano_history", "restore search history",
                                  "create separate position history", "restore drive-prefixed position"};
    const char *edit = "A:/HISTHOME/HEDIT.TXT";
    struct dos_comline command;
    FILE *log = fopen("A:/HISTORY.LOG", "w");
    int test, failures = 0;
    if (!log) return 2;
    *(uint32_t *)env.bytes = sizeof(env.bytes);
    memcpy(env.bytes + 4, variables, sizeof(variables));
    for (test = 0; test < 4; test++) {
        int result, pass;
        if (test == 1) {
            static const char backslashes[] = "NANO_KEYFILE=A:/HKEY.BIN\0LANG=C\0"
                "HOME=A:\\HISTHOME\\\0XDG_DATA_HOME=A:/HXDGHOME\0";
            memset(env.bytes + 4, 0, sizeof(env.bytes) - 4);
            memcpy(env.bytes + 4, backslashes, sizeof(backslashes));
        }
        if (!write_file(edit, test < 2 ? "alpha needle omega\n" : "one\ntwo\n") ||
            !write_file("A:/HKEY.BIN", keys[test])) return 2;
        sprintf(command.buffer, "-I %s %s", test < 2 ? "-H" : "-P", edit);
        command.len = strlen(command.buffer);
        result = _dos_loadexec("A:/HCONF.X", &command, env.bytes);
        pass = result == 0 && matches("A:/HISTHOME/etc/nano_history", "needle\n\n\n\n");
        if (test == 1) pass &= matches(edit, "alpha !needle omega\n");
        if (test == 2) {
            FILE *positions = fopen("A:/HISTHOME/etc/filepos_history", "rb");
            pass &= positions != NULL;
            if (positions) fclose(positions);
        }
        if (test == 3) pass &= matches(edit, "one\n!two\n");
        fprintf(log, "%s: %s (exit=%d)\n", labels[test], pass ? "PASS" : "FAIL", result);
        fflush(log);
        if (!pass) failures++;
    }
    fclose(log);
    return failures ? 1 : 0;
}
