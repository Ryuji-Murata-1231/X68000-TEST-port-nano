/* Human68k/XM6 only.  Includes process startup/exit; edits are discarded.
 * BOLD.X/BNEW.X and BSOURCE.C must be placed on A: before running. */
#include <x68k/dos.h>
#include <x68k/iocs.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static unsigned long ticks(void)
{
    struct iocs_time t = _iocs_ontime();
    return (unsigned long)t.day * 8640000UL + (unsigned long)t.sec;
}

int main(void)
{
    static union { uint32_t align; char bytes[1024]; } env;
    static const char variables[] =
        "NANO_KEYFILE=A:/BKEY.BIN\0LANG=ja_JP\0HOME=A:/\0";
    static const char *names[] = {"A:/BOLD.X", "A:/BNEW.X"};
    static const char *labels[] = {"open/exit", "8 pairs column 1", "8 pairs column 20"};
    struct dos_comline command;
    FILE *log = fopen("A:/BPERF.LOG", "w");
    int version, scenario, n;
    if (!log) return 2;
    *(uint32_t *)env.bytes = sizeof(env.bytes);
    memcpy(env.bytes + 4, variables, sizeof(variables));
    for (version = 0; version < 2; version++) {
        for (scenario = 0; scenario < 3; scenario++) {
            unsigned long start;
            int result;
            FILE *keys = fopen("A:/BKEY.BIN", "wb");
            if (!keys) return 2;
            if (scenario) for (n = 0; n < 8; n++) fputs("a\b", keys);
            fputc(24, keys);
            if (scenario) fputc('n', keys);
            fclose(keys);
            sprintf(command.buffer, "-I +150,%d A:/BSOURCE.C", scenario == 2 ? 20 : 1);
            command.len = strlen(command.buffer);
            start = ticks();
            result = _dos_loadexec(names[version], &command, env.bytes);
            fprintf(log, "%s %s: %lu ms, exit=%d\n",
                    version ? "new" : "old", labels[scenario], (ticks()-start)*10, result);
            fflush(log);
            if (result) { fclose(log); return 1; }
        }
    }
    fclose(log);
    return 0;
}
