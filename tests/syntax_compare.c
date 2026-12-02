/* Compare every optimized C rule with the actual target regex engine. */
#include "syntax_fast.h"
#include "syntax_fast_table.h"
#include "syntax_corpus.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int __collate_load_error=1;
int __collate_range_cmp(int a,int b) {return a-b;}

/* Exercise the editor's access pattern: every rule sees the same line, and
   the next edit can change bytes while keeping both its address and length. */
static int compare_line(const char *line,regex_t compiled[],const int kinds[],
                        unsigned edit,unsigned *checks)
{
    size_t length=strlen(line);
    struct {size_t offset;int flags;size_t count;} probes[]={
        {0,0,1},{0,0,1},{length/2,REG_NOTBOL,1},
        {length?1:0,REG_NOTBOL|REG_NOTEOL,1},{length,REG_NOTBOL,1},
        {0,REG_NOTEOL,1},{0,REG_STARTEND,1},{0,0,0},{0,0,2},{0,0,1}
    };
    for(unsigned q=0;q<sizeof(probes)/sizeof(*probes);q++) {
        const char *text=line+probes[q].offset;
        for(unsigned i=0;i<X68_SYNTAX_PATTERNS;i++) {
            unsigned rule=(edit+i)%X68_SYNTAX_PATTERNS;
            if((edit+q)%2)rule=X68_SYNTAX_PATTERNS-1-rule;
            regmatch_t expected[2]={{-1,-1},{-1,-1}},actual[2];
            if(probes[q].flags & REG_STARTEND) {
                expected[0].rm_so=length>3?1:0;
                expected[0].rm_eo=length>3?length-1:length;
            }
            memcpy(actual,expected,sizeof(actual));
            int left=regexec(&compiled[rule],text,probes[q].count,expected,probes[q].flags);
            int right=x68_syntax_exec(kinds[rule],&compiled[rule],text,probes[q].count,
                                      actual,probes[q].flags);
            (*checks)++;
            int differs=left!=right;
            if(!left && !right)for(size_t j=0;j<probes[q].count;j++)
                if(expected[j].rm_so!=actual[j].rm_so || expected[j].rm_eo!=actual[j].rm_eo)
                    differs=1;
            if(differs) {
                printf("FAIL mutable edit=%u length=%lu rule=%u probe=%u offset=%lu "
                       "flags=%d count=%u results=%d/%d first=[%ld,%ld]/[%ld,%ld]\n",
                       edit,(unsigned long)length,rule,q,(unsigned long)probes[q].offset,
                       probes[q].flags,(unsigned)probes[q].count,left,right,
                       (long)expected[0].rm_so,(long)expected[0].rm_eo,
                       (long)actual[0].rm_so,(long)actual[0].rm_eo);
                return 0;
            }
        }
    }
    return 1;
}

static int mutable_lines(void)
{
    static regex_t compiled[X68_SYNTAX_PATTERNS];
    int kinds[X68_SYNTAX_PATTERNS];
    static const char *const revisions[]={
        "int TODO return;", "int TOdO return;", "int TOdO return_",
        "#if 0xAB'0 and true\n#endif", "\x83\x5c int FIXME \x93\xfa", "", "TODO"
    };
    static const size_t widths[]={255,256,257,1023,1024,1025,2048,1024,255};
    char line[2049];
    unsigned edit=0,checks=0;
    for(unsigned i=0;i<X68_SYNTAX_PATTERNS;i++) {
        int flags=REG_EXTENDED|(i%2?REG_NEWLINE:0);
        if(regcomp(&compiled[i],x68_syntax_patterns[i].pattern,flags))return 2;
        kinds[i]=x68_syntax_kind(x68_syntax_patterns[i].pattern,flags);
    }
    for(unsigned i=0;i<sizeof(revisions)/sizeof(*revisions);i++) {
        strcpy(line,revisions[i]);
        if(!compare_line(line,compiled,kinds,edit++,&checks))return 1;
    }
    for(unsigned i=0;i<sizeof(widths)/sizeof(*widths);i++) {
        size_t width=widths[i];
        memset(line,' ',width);
        memcpy(line,"return;",7);
        memcpy(line+width/2," FIXME ",7);
        memcpy(line+width-4,"TODO",5);
        if(!compare_line(line,compiled,kinds,edit++,&checks))return 1;
        line[width-1]='X';  /* Same buffer and length; last word no longer TODO. */
        if(!compare_line(line,compiled,kinds,edit++,&checks))return 1;
    }
    for(unsigned i=0;i<X68_SYNTAX_PATTERNS;i++)regfree(&compiled[i]);
    printf("PASS mutable line: %u comparisons across %u edits, rule orders, offsets and flags\n",
           checks,edit);
    return 0;
}

int main(int argc,char **argv)
{
    unsigned p,n,mode,ef,count=0,fast=0;
    if(argc>1 && !strcmp(argv[1],"mutable"))return mutable_lines();
    int requested=argc>1?atoi(argv[1]):-1;
    for(p=0;p<sizeof(x68_syntax_patterns)/sizeof(*x68_syntax_patterns);p++)
    for(mode=0;mode<4;mode++) {
        regex_t regex;
        int flags=REG_EXTENDED|(mode&1?REG_NEWLINE:0)|(mode&2?REG_ICASE:0);
        int kind=x68_syntax_kind(x68_syntax_patterns[p].pattern,flags);
        if(requested>=0 && p!=(unsigned)requested)continue;
        if(regcomp(&regex,x68_syntax_patterns[p].pattern,flags))return 2;
        if(kind)fast++;
        for(n=0;n<sizeof(corpus)/sizeof(*corpus);n++)for(ef=0;ef<5;ef++) {
            regmatch_t a[1],b[1];
            int options=(ef&1?REG_NOTBOL:0)|(ef&2?REG_NOTEOL:0),left,right;
            a[0].rm_so=b[0].rm_so=1;
            a[0].rm_eo=b[0].rm_eo=strlen(corpus[n]);
            if(ef==4){options=REG_STARTEND;a[0].rm_so=b[0].rm_so=0;}
            left=regexec(&regex,corpus[n],1,a,options);
            if (ef < 2)
                right = x68_syntax_paint_single(kind, x68_syntax_word_only(kind) ? NULL : &regex,
                                                corpus[n], b, options == 0);
            else
                right=x68_syntax_exec(kind,&regex,corpus[n],1,b,options);
            count++;
            if(left!=right || (!left && (a[0].rm_so!=b[0].rm_so || a[0].rm_eo!=b[0].rm_eo))) {
                printf("FAIL pattern=%u kind=%d corpus=%u mode=%u flags=%d: %d [%ld,%ld] / %d [%ld,%ld]\n",
                    p,kind,n,mode,options,left,(long)a[0].rm_so,(long)a[0].rm_eo,
                    right,(long)b[0].rm_so,(long)b[0].rm_eo);return 1;
            }
        }
        regfree(&regex);
    }
    printf("PASS syntax regex: %u comparisons; %u accelerated rules/modes; offsets, flags, custom fallback\n",count,fast);
    return 0;
}
