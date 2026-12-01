/* C syntax regex acceleration. GPL-3.0-or-later. */
#ifndef X68_SYNTAX_FAST_H
#define X68_SYNTAX_FAST_H
#include <sys/types.h>
#include <regex.h>
int x68_syntax_kind(const char *pattern,int flags);
int x68_syntax_exec(int kind,const regex_t *regex,const char *text,
                    size_t count,regmatch_t matches[],int flags);
#endif
