/* Profile compilation and matching on actual Human68k hardware/XM6. */
#include "syntax_fast.h"
#include "syntax_fast_table.h"
#include <x68k/iocs.h>
#include <stdio.h>
#include <string.h>
int __collate_load_error=1;
int __collate_range_cmp(int a,int b) {return a-b;}
static char lines[512][512];
static unsigned long ticks(void)
{
    struct iocs_time t=_iocs_ontime();
    return (unsigned long)t.day*8640000UL+t.sec;
}

/* The generated catalog stores the end expression of a multiline rule
   immediately after its start. Keep both compiled while visiting lines. */
static struct rule { regex_t regex; int kind,paired,inside; } rules[X68_SYNTAX_PATTERNS];
struct stats { unsigned long calls,suffixes,matches,digest; int error; };

static size_t char_bytes(const char *s)
{
    unsigned a=(unsigned char)s[0];
    if((a>=0x81 && a<=0x9f) || (a>=0xe0 && a<=0xfc)) {
        unsigned b=(unsigned char)s[1];
        if((b>=0x40 && b<=0x7e) || (b>=0x80 && b<=0xfc))return 2;
    }
    return 1;
}

/* draw_row's till_x at the left edge of a 96-column window, tabsize 8. */
static size_t visible_bytes(const char *s)
{
    size_t bytes=0,columns=0;
    while(s[bytes] && columns<96) {
        unsigned c=(unsigned char)s[bytes];
        size_t length=char_bytes(s+bytes);
        if(c=='\t')columns+=8-columns%8;
        else if(c<32 || c==127)columns+=2;
        else columns+=length;
        bytes+=length;
    }
    return bytes;
}

static int match_at(unsigned p,unsigned line,size_t pos,regmatch_t *m,struct stats *stats)
{
    int rc=x68_syntax_exec(rules[p].kind,&rules[p].regex,lines[line]+pos,
                           1,m,pos?REG_NOTBOL:0);
    stats->calls++;
    if(pos)stats->suffixes++;
    stats->digest=stats->digest*33+p+line+pos;
    if(rc) {
        if(rc!=REG_NOMATCH)stats->error=1;
        return 0;
    }
    stats->matches++;
    stats->digest=stats->digest*33+m->rm_so;
    stats->digest=stats->digest*33+m->rm_eo;
    return 1;
}

/* A multiline rule searches only for its end while a previous line is
   open. After the close, resume searching on the remaining suffix. This
   gives the same succession of calls in precalc_multicolorinfo/draw_row. */
static void scan_rule(unsigned p,unsigned n,size_t visible,struct stats *stats)
{
    size_t pos=0;
    regmatch_t m;
    if(rules[p].inside) {
        if(!match_at(p+1,n,0,&m,stats))return;
        pos=m.rm_eo;
        rules[p].inside=0;
    }
    while((rules[p].paired || pos<visible) && match_at(p,n,pos,&m,stats)) {
        size_t start=pos+m.rm_so;
        pos+=m.rm_eo;
        if(rules[p].paired) {
            if(!match_at(p+1,n,pos,&m,stats)) {
                rules[p].inside=1;
                return;
            }
            pos+=m.rm_eo;
        } else if(start>=visible)return;
        if(pos==start) {
            if(!lines[n][pos])return;
            pos+=char_bytes(lines[n]+pos);
        }
    }
}

static void report(FILE *log,const char *label,unsigned long start,const struct stats *s)
{
    fprintf(log,"%s %lu ms calls=%lu suffixes=%lu matches=%lu digest=%08lx\n",
            label,(ticks()-start)*10,s->calls,s->suffixes,s->matches,s->digest);
    fflush(log);
}

static int workload(const char *source,const char *output)
{
    static size_t visible[512];
    struct stats precalc={0},draw={0};
    unsigned n,p,count=0,compiled=0;
    int last_newline=0,rc=2;
    FILE *input=fopen(source,"rb"),*log=NULL;
    if(!input)return 2;
    while(count<512 && fgets(lines[count],sizeof(lines[count]),input)) {
        size_t len=strlen(lines[count]);
        last_newline=len && lines[count][len-1]=='\n';
        if(!last_newline && !feof(input))goto done;
        lines[count][strcspn(lines[count],"\r\n")]=0;
        visible[count]=visible_bytes(lines[count]);
        count++;
    }
    if(ferror(input) || !feof(input) || (count==512 && last_newline))goto done;
    if(last_newline || !count)count++; /* nano's final empty line */
    log=fopen(output,"w");
    if(!log)goto done;
    unsigned long start=ticks();
    for(p=0;p<X68_SYNTAX_PATTERNS;p++) {
        const char *pattern=x68_syntax_patterns[p].pattern;
        rules[p].kind=x68_syntax_kind(pattern,REG_EXTENDED);
        if(regcomp(&rules[p].regex,pattern,REG_EXTENDED))goto done;
        compiled++;
        if(p && (!strcmp(pattern,"(^|[^\\])$") || !strcmp(pattern,"\\*/")))
            rules[p-1].paired=1;
    }
    fprintf(log,"lines=%u patterns=%u compile=%lu ms\n",count,(unsigned)X68_SYNTAX_PATTERNS,
            (ticks()-start)*10);
    start=ticks();
    for(p=0;p<X68_SYNTAX_PATTERNS;p++)if(rules[p].paired) {
        for(n=0;n<count;n++)scan_rule(p,n,visible[n],&precalc);
        rules[p].inside=0;
        p++;
    }
    report(log,"precalc/rule-major",start,&precalc);
    start=ticks();
    for(n=0;n<count;n++)for(p=0;p<X68_SYNTAX_PATTERNS;p++) {
        scan_rule(p,n,visible[n],&draw);
        if(rules[p].paired)p++;
    }
    report(log,"draw/line-major",start,&draw);
    rc=precalc.error || draw.error;
done:
    while(compiled)regfree(&rules[--compiled].regex);
    fclose(input);
    if(log && fclose(log))return 2;
    return rc;
}

int main(int argc,char **argv)
{
    if(argc>1 && !strcmp(argv[1],"workload"))
        return argc==4?workload(argv[2],argv[3]):2;
    int only_new=argc>1;
    FILE *input=fopen("A:/REALSC.C","r"),*log=fopen(only_new?"A:/COSTNEW.LOG":"A:/COST.LOG","w");
    unsigned p,n,count=0;
    unsigned long total_compile=0,total_old=0,total_new=0;
    if(!input || !log)return 2;
    (void)argv;
    while(count<512 && fgets(lines[count],512,input)) {
        lines[count][strcspn(lines[count],"\r\n")]=0;count++;
    }
    fclose(input);
    for(p=0;p<sizeof(x68_syntax_patterns)/sizeof(*x68_syntax_patterns);p++) {
        regex_t regex;regmatch_t match[1];unsigned long start,compile,old,new;
        int kind=x68_syntax_kind(x68_syntax_patterns[p].pattern,REG_EXTENDED);
        start=ticks();if(regcomp(&regex,x68_syntax_patterns[p].pattern,REG_EXTENDED))return 2;
        compile=ticks()-start;
        start=ticks();
        if(!only_new)for(n=0;n<count;n++)regexec(&regex,lines[n],1,match,0);
        old=ticks()-start;
        start=ticks();
        for(n=0;n<count;n++)x68_syntax_exec(kind,&regex,lines[n],1,match,0);
        new=ticks()-start;regfree(&regex);
        total_compile+=compile;total_old+=old;total_new+=new;
        fprintf(log,"rule %u kind %d: compile %lu ms, old %lu ms, new %lu ms / %u lines\n",
                p,kind,compile*10,old*10,new*10,count);fflush(log);
    }
    fprintf(log,"TOTAL compile=%lu ms, old matching=%lu ms, new matching=%lu ms\n",
            total_compile*10,total_old*10,total_new*10);
    fclose(log);return 0;
}
