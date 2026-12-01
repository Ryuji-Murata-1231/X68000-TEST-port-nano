/* Check full-file saving after a syntax-colored edit on Human68k. */
#include <x68k/dos.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    static union { uint32_t align; char bytes[1024]; } env;
    static const char variables[] =
        "NANO_KEYFILE=A:/C3KEY.BIN\0LANG=ja_JP\0HOME=A:/\0";
    const char *editors[] = {"A:/SOLDNANO.X", "A:/SNEWNANO.X"};
    const char *files[] = {"A:/C3SO.C", "A:/C3SN.C"};
    FILE *keys = fopen("A:/C3KEY.BIN", "wb");
    FILE *log;
    if (!keys) return 2;
    fputs("\b\017\r\030", keys);
    if (fclose(keys)) return 2;
    log = fopen("A:/C3SAVE.LOG", "w");
    if (!log) return 2;
    *(uint32_t *)env.bytes = sizeof(env.bytes);
    memcpy(env.bytes + 4, variables, sizeof(variables));
    for (unsigned i = 0; i < 2; i++) {
        struct dos_comline command;
        snprintf(command.buffer, sizeof(command.buffer), "-I +150,2 %s", files[i]);
        command.len = strlen(command.buffer);
        int result = _dos_loadexec(editors[i], &command, env.bytes);
        fprintf(log, "%s exit=%d\n", files[i], result);
        fflush(log);
        if (result) { fclose(log); return 1; }
    }
    return fclose(log) ? 2 : 0;
}
