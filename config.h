/* GNU nano 9.3 / elf2x68k Newlib configuration. GPL-3.0-or-later. */
#ifndef X68_NANO_CONFIG_H
#define X68_NANO_CONFIG_H
#define _GNU_SOURCE 1
#include <stdbool.h>
#include <stdint.h>
#define VERSION "9.3"
#define PACKAGE "nano"
#define PACKAGE_STRING "GNU nano 9.3 (Human68k/Newlib)"
#define ENABLE_NLS 1
#define HAVE_LIBINTL_H 1
#define SYSCONFDIR "/etc"
#define LOCALEDIR "."
#define HAVE_LIMITS_H 1
#define HAVE_USE_DEFAULT_COLORS 1
#define NANO_REG_EXTENDED REG_EXTENDED
#define SA_RESETHAND 0
#define ENABLE_HELP 1
#define ENABLE_HISTORIES 1
#define ENABLE_LINENUMBERS 1
#define ENABLE_MULTIBUFFER 1
#define ENABLE_WRAPPING 1
#define ENABLE_JUSTIFY 1
#define ENABLE_COMMENT 1
#define ENABLE_WORDCOMPLETION 1
#define ENABLE_BROWSER 1
#define ENABLE_TABCOMP 1
#define ENABLE_NANORC 1
#define ENABLE_COLOR 1
#define ENABLE_OPERATINGDIR 1
/* Human68k has no Unix process/job-control model or termios. */
#include "compat.h"
#endif
