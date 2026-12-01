/* GPL-3.0-or-later */
#ifndef X68_NANO_COMPAT_H
#define X68_NANO_COMPAT_H
#include <sys/types.h>
#include <sys/stat.h>
#include <signal.h>
#include <time.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include "port/syntax_fast.h"
#include "port/lockname.h"
int x68_stat(const char *path,struct stat *st);
#define stat(...) x68_stat(__VA_ARGS__)
#define lstat stat
#define futimens x68_futimens
int x68_futimens(int fd, const struct timespec times[2]);
char *x68_realpath(const char *path, char *resolved);
#define realpath x68_realpath
int x68_sigaction(int sig, const struct sigaction *act, struct sigaction *old);
#define sigaction(...) x68_sigaction(__VA_ARGS__)
#undef SIGWINCH
#undef SIGTSTP
#undef SIGCONT
#undef SIGSTOP
#undef SIGKILL
int x68_isatty(int fd);
#define isatty x68_isatty
#define getline __getline
int x68_mkstemps(char *path,int suffix);
#define mkstemps(...) x68_mkstemps(__VA_ARGS__)
#define mkstemp(path) x68_mkstemps(path,0)
char *x68_backup_name(const char *path);
unsigned long x68_process_id(void);
void x68_load_builtin_syntax(void);
#endif
