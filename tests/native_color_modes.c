/* Run under Human68k/XM6 beside NANO.X, PERF.X, SCROLL.X and TVCHECK.X.
 * Compare the same executable with NANO_COLORS=8 and NANO_COLORS=4.
 * GPL-3.0-or-later. */
#include <x68k/dos.h>
#include <x68k/iocs.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static unsigned long ticks(void)
{
    struct iocs_time now = _iocs_ontime();
    return (unsigned long)now.day * 8640000UL + now.sec;
}

int main(void)
{
    static union {uint32_t align; char bytes[512];} env;
    static const int modes[] = {8, 4, 4, 8};
    FILE *log = fopen("A:/MODES.LOG", "w");
    if (!log)
        return 2;
    FILE *initial_keys = fopen("A:/KEYS.BIN", "wb");
    if (!initial_keys)
        return 2;
    fputc(24, initial_keys);
    fclose(initial_keys);
    env.align = sizeof(env);
    for (int trial = 0; trial < 4; trial++) {
        char *entry = env.bytes + 4;
        entry += sprintf(entry, "NANO_COLORS=%d", modes[trial]) + 1;
        entry += sprintf(entry, "NANO_KEYFILE=A:/KEYS.BIN") + 1;
        entry += sprintf(entry, "LANG=ja_JP") + 1;
        entry += sprintf(entry, "HOME=A:/") + 1;
        *entry = 0;
        for (int task = 0; task < 5; task++) {
            struct dos_comline command;
            const char *program;
            char output[48];
            if (task == 0) {
                program = "A:/TVCHECK.X";
                strcpy(command.buffer, "self");
            } else if (task == 1 || task == 2) {
                program = task == 1 ? "A:/PERF.X" : "A:/SCROLL.X";
                sprintf(command.buffer, "A:/%s%d.LOG", task == 1 ? "P" : "S", trial);
            } else {
                FILE *keys = fopen("A:/KEYS.BIN", "wb");
                if (!keys)
                    return 2;
                if (task == 4) {
                    for (int n = 0; n < 12; n++)
                        fputs("\033=", keys);
                    for (int n = 0; n < 12; n++)
                        fputs("\033-", keys);
                }
                fputs("!\017\r\030", keys);
                fclose(keys);
                program = "A:/NANO.X";
                sprintf(command.buffer, "-ISl A:/%s%d.C", task == 3 ? "OPEN" : "EDIT", trial);
            }
            command.len = strlen(command.buffer);
            unsigned long start = ticks();
            int status = _dos_loadexec(program, &command, env.bytes);
            fprintf(log, "trial=%d colors=%d task=%d time=%lu ms exit=%d\n",
                    trial, modes[trial], task, (ticks() - start) * 10, status);
            fflush(log);
            /* Keep each mode's pixel-validation log. */
            if (task == 0) {
                sprintf(output, "A:/V%d.LOG", trial);
                FILE *in = fopen("A:/TVSELF.LOG", "rb");
                FILE *out = fopen(output, "wb");
                if (!in || !out)
                    return 2;
                int byte;
                while ((byte = fgetc(in)) != EOF)
                    fputc(byte, out);
                fclose(in);
                fclose(out);
            }
            if (status) {
                fclose(log);
                return 1;
            }
        }
    }
    fclose(log);
    return 0;
}
