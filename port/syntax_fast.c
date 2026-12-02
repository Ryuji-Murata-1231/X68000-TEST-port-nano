/* Exact whole-word DFA and necessary-character filters for the C catalog.
 * Search regexes and arbitrary user expressions retain the original engine.
 * GPL-3.0-or-later. */
#include "syntax_fast.h"
#include <ctype.h>
#include <stdint.h>
#include <string.h>
#include "syntax_fast_table.h"

/* Search once per word start.  Keep a rule eligible until that start is
   exhausted: a later accepting state can extend its leftmost match. */
static unsigned scan_words(const char *text, int flags, unsigned wanted,
                           regmatch_t *single, regmatch_t *by_rule)
{
    const char *p = text;
    unsigned found = 0;

    while (*p) {
        const char *next;
        unsigned state = X68_SYNTAX_START, here = 0;

        if (!x68_word_byte[(unsigned char)*p]) {
            p++;
            continue;
        }
        if (p != text || !(flags & REG_NOTBOL)) {
            for (next = p; *next; next++) {
                unsigned accepted;
                state = x68_syntax_next[state][x68_syntax_classes[(unsigned char)*next]];
                if (!state)
                    break;
                accepted = x68_syntax_accept[state] & wanted;
                if (!accepted || !x68_word_byte[(unsigned char)*next] ||
                    x68_word_byte[(unsigned char)next[1]] ||
                    (!next[1] && (flags & REG_NOTEOL)))
                    continue;
                here |= accepted;
                if (single) {
                    single->rm_so = p - text;
                    single->rm_eo = next + 1 - text;
                } else {
                    for (unsigned i = 0; accepted; i++, accepted >>= 1)
                        if (accepted & 1) {
                            by_rule[i].rm_so = p - text;
                            by_rule[i].rm_eo = next + 1 - text;
                        }
                }
            }
            found |= here;
            wanted &= ~here;
            if (!wanted)
                break;
        }
        /* A new match can start after punctuation inside a numeric literal.
           Skip only this run of word characters, even if the DFA read ahead. */
        do {
            p++;
        } while (x68_word_byte[(unsigned char)*p]);
    }
    return found;
}

/* The painter tries each color rule on the same line, interspersed with
   REG_NOTBOL searches on suffixes.  The address only detects repeated base
   searches.  Compare the saved bytes before using any saved offsets because
   edits and the allocator can reuse the address. */
static int match_words(unsigned rule, const char *text, size_t count,
                       regmatch_t matches[], int flags)
{
    enum { CACHE_LIMIT = 1024 };
    static uintptr_t previous_base;
    static int skip_cache;
    static char saved[CACHE_LIMIT + 1];
    static regmatch_t by_rule[X68_SYNTAX_WORDS];
    static unsigned present;
    unsigned mask = 1U << rule;
    regmatch_t match;

    if (flags == 0) {
        if (previous_base == (uintptr_t)text) {
            /* Once an oversized line has been seen, leave later rules on
               the single-rule path until the painter changes line address.
               A shortened line here still gets its current bytes scanned. */
            if (skip_cache)
                goto single_rule;
            if (strcmp(saved, text) != 0) {
                size_t len = 0;
                while (len <= CACHE_LIMIT && text[len])
                    len++;
                if (len > CACHE_LIMIT) {
                    skip_cache = 1;
                    goto single_rule;
                }
                memcpy(saved, text, len + 1);
                present = scan_words(text, 0, (1U << X68_SYNTAX_WORDS) - 1,
                                     NULL, by_rule);
            }
            if (!(present & mask))
                return REG_NOMATCH;
            if (count)
                matches[0] = by_rule[rule];
            return 0;
        }
        previous_base = (uintptr_t)text;
        skip_cache = 0;
    }
single_rule:
    if (!scan_words(text, flags, mask, &match, NULL))
        return REG_NOMATCH;
    if (count)
        matches[0] = match;
    return 0;
}

int x68_syntax_kind(const char *pattern,int flags)
{
    unsigned i;
    static int ascii_classes=-1;
    if(!(flags&REG_EXTENDED) || (flags&~(REG_EXTENDED|REG_NEWLINE)))return 0;
    if(ascii_classes<0) {
        ascii_classes=1;
        for(i=0;i<256;i++)
            if((!!isupper(i)!=(i>='A' && i<='Z')) ||
               (!!islower(i)!=(i>='a' && i<='z')) ||
               (!!isdigit(i)!=(i>='0' && i<='9')) ||
               (!!isalnum(i)!=((i>='A' && i<='Z') || (i>='a' && i<='z') || (i>='0' && i<='9'))) ||
               (!!isblank(i)!=(i==' ' || i=='\t')))ascii_classes=0;
    }
    if(!ascii_classes)return 0;
    for(i=0;i<sizeof(x68_syntax_patterns)/sizeof(*x68_syntax_patterns);i++)
        if(!strcmp(pattern,x68_syntax_patterns[i].pattern))return x68_syntax_patterns[i].kind;
    return 0;
}
/* The single-line painter requests only the whole match, with 0 or NOTBOL.
   Known-valid word expressions can answer every such query with the DFA.
   Multiline rule pairs keep their normal compiled start and end objects. */
bool x68_syntax_word_only(int kind)
{
#ifdef X68_SYNTAX_REFERENCE
    (void)kind;
    return false;
#else
    return X68_SYNTAX_REVIEWED && kind > 0 && kind <= X68_SYNTAX_WORDS;
#endif
}

int x68_syntax_paint_single(int kind, const regex_t *regex, const char *text,
                            regmatch_t *match, bool at_start)
{
    int flags = at_start ? 0 : REG_NOTBOL;
    if (regex == NULL)
        return match_words(kind - 1, text, 1, match, flags);
    return x68_syntax_exec(kind, regex, text, 1, match, flags);
}

int x68_syntax_exec(int kind,const regex_t *regex,const char *text,
                    size_t count,regmatch_t matches[],int flags)
{
    const char *p,*end=NULL,*start=NULL;
#ifdef X68_SYNTAX_REFERENCE
    kind=0;
#endif
    if(count>1 || (flags&~(REG_NOTBOL|REG_NOTEOL)))kind=0;
    if(kind==102) {
        /* Preprocessor continuation: empty line, or a last byte other than
           backslash. Embedded newlines keep the engine's REG_NEWLINE rules. */
        if(strchr(text,'\n'))return regexec(regex,text,count,matches,flags);
        p=text+strlen(text);
        if(!(flags&REG_NOTEOL)) {
            if(p>text && p[-1]!='\\'){start=p-1;end=p;}
            else if(p==text && !(flags&REG_NOTBOL))start=end=text;
        }
    } else if(kind==100 || kind==101) {
        start=strstr(text,kind==100?"/*":"*/");
        if(start)end=start+2;
    } else if(kind==105) {
        /* Preserve the catalog's POSIX leftmost-longest expression.
           A quote after a backslash can close the match or remain inside
           it, even when that backslash itself follows another backslash. */
        if(strchr(text,'\n'))return regexec(regex,text,count,matches,flags);
        for(p=text;*p;p++) {
            const char *next;
            if(*p=='"') {
                for(next=p+1;*next;next++) {
                    if(*next!='"')continue;
                    end=next+1;
                    if(next==p+1 || next[-1]!='\\')break;
                }
            } else if(*p=='#') {
                next=p+1;
                while(*next==' ' || *next=='\t')next++;
                if(strncmp(next,"include",7))continue;
                next+=7;
                while(*next==' ' || *next=='\t')next++;
                if(*next!='<' || !next[1] || next[1]=='>')continue;
                next=strchr(next+1,'>');
                if(next)end=next+1;
            }
            if(end){start=p;break;}
        }
    } else if(kind==103 || kind==104) {
        unsigned mask=kind==103 ? X68_DIRECTIVE_IF : X68_DIRECTIVE_OTHER;
        unsigned state=X68_SYNTAX_START;
        /* On a physical nano line the anchor permits only position zero.
           For embedded newlines, use the compiled regex's anchor behavior. */
        if(strchr(text,'\n'))return regexec(regex,text,count,matches,flags);
        if(flags&REG_NOTBOL)return REG_NOMATCH;
        p=text;
        while(*p==' ' || *p=='\t')p++;
        if(*p!='#')return REG_NOMATCH;
        p++;
        while(*p==' ' || *p=='\t')p++;
        if(!*p && kind==104 && !(flags&REG_NOTEOL))end=p;
        while(*p && state) {
            state=x68_syntax_next[state][x68_syntax_classes[(unsigned char)*p++]];
            if((x68_syntax_accept[state]&mask) && !x68_word_byte[(unsigned char)*p] &&
               (*p || !(flags&REG_NOTEOL))) {
                end=p;
                break;
            }
        }
        if(end)start=text;
    } else if(kind>0 && kind<=X68_SYNTAX_WORDS) {
        return match_words(kind - 1, text, count, matches, flags);
    } else {
        /* These are necessary prerequisites, never substitutes for matching. */
        switch(kind) {
        case -1: if(!strchr(text,':'))return REG_NOMATCH;break;
        case -2: if(!strchr(text,'\''))return REG_NOMATCH;break;
        case -3: if(!strstr(text,"__"))return REG_NOMATCH;break;
        case -6: if(!strstr(text,"//"))return REG_NOMATCH;break;
        case -7: p=text+strlen(text);
                 if(p>text && !isspace((unsigned char)p[-1]) && !strchr(text,'\n'))return REG_NOMATCH;
                 break;
        }
        return regexec(regex,text,count,matches,flags);
    }
    if(!start)return REG_NOMATCH;
    if(count){matches[0].rm_so=start-text;matches[0].rm_eo=end-text;}
    return 0;
}
