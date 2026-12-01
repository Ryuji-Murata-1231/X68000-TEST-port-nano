/* Human68k/XM6 integration test. Temporarily owns /etc/nanorc; use only
 * on an isolated test drive with no existing configuration. The host
 * must restore its configuration template after this test finishes. */
#include <x68k/dos.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int write_file(const char *name, const char *text)
{
    FILE *file = fopen(name, "wb");
    if (!file) return 0;
    if (fputs(text, file) < 0) { fclose(file); return 0; }
    return fclose(file) == 0;
}

static int run_tests(void)
{
    static union { uint32_t align; char bytes[1024]; } env;
    static const char variables[] =
        "NANO_KEYFILE=A:/RKEY.BIN\0LANG=C\0HOME=A:/RCHOME\0XDG_CONFIG_HOME=A:/RCHOME\0";
    static const char *labels[] = {"auto root config", "-I skips config",
        "-f replaces default", "missing default", "HOME unset", "ignore cwd config"};
    static const char *args[] = {"", "-I ", "-f A:/RCUSTOM.NRC ", "", "", ""};
    static const char *expected[] = {"    X\n", "\tX\n", "      X\n", "\tX\n", "    X\n", "    X\n"};
    struct dos_comline command;
    FILE *log = fopen("A:/RCONFIG.LOG", "w");
    int test, failures = 0;
    if (!log) return 2;
    *(uint32_t *)env.bytes = sizeof(env.bytes);
    memcpy(env.bytes + 4, variables, sizeof(variables));
    if (!write_file("A:/RKEY.BIN", "\tX\017\r\030") ||
        !write_file("A:/RCUSTOM.NRC", "set tabstospaces\nset tabsize 6\n") ||
        !write_file("A:/RCHOME/NANORC", "set tabstospaces\nset tabsize 3\n")) return 2;
    /* Read from a subdirectory, so /etc must mean drive root, not ./etc. */
    if (_dos_chdir("A:/RCWORK") < 0) return 2;
    for (test = 0; test < 6; test++) {
        char buffer[64];
        FILE *file;
        size_t length;
        int result, pass;
        if (test == 3) remove("A:/ETC/NANORC");
        else if (!write_file("A:/ETC/NANORC", "set tabstospaces\nset tabsize 4\n")) return 2;
        if (test == 4) {
            static const char nohome[] = "NANO_KEYFILE=A:/RKEY.BIN\0LANG=C\0";
            memset(env.bytes + 4, 0, sizeof(env.bytes) - 4);
            memcpy(env.bytes + 4, nohome, sizeof(nohome));
        }
        if (test == 5 && !write_file("NANORC", "set tabstospaces\nset tabsize 2\n")) return 2;
        if (!write_file("REDIT.TXT", "")) return 2;
        sprintf(command.buffer, "%sREDIT.TXT", args[test]);
        command.len = strlen(command.buffer);
        result = _dos_loadexec("A:/RCONF.X", &command, env.bytes);
        file = fopen("REDIT.TXT", "rb");
        if (!file) return 2;
        length = fread(buffer, 1, sizeof(buffer), file);
        fclose(file);
        pass = result == 0 && length == strlen(expected[test]) &&
               !memcmp(buffer, expected[test], length);
        fprintf(log, "%s: %s (exit=%d, bytes=%lu)\n", labels[test],
                pass ? "PASS" : "FAIL", result, (unsigned long)length);
        fflush(log);
        if (!pass) failures++;
    }
    fclose(log);
    return failures ? 1 : 0;
}

int main(void)
{
    char original[1024];
    int result;
    if (!getcwd(original, sizeof(original))) return 2;
    result = run_tests();
    if (_dos_chdir(original) < 0) return 2;
    return result;
}
