/* Differential corpus: this runs against pristine and optimized Newlib. */
#include <sys/types.h>
#include <regex.h>
#include <stdio.h>
#include <string.h>
int __collate_load_error=1;
int __collate_range_cmp(int a,int b) {return a-b;}
static const char *patterns[]={
    "", "a", "ab", "^a", "b$", "^$", ".*", "a*", "a+", "a?b",
    "a|b", "(a|ab)*b", "((a|b)+)?c", "(ab){0,3}", "(a?)*", "(a*)*",
    "[^a]+", "[[:alpha:]_][[:alnum:]_]*", "[[:<:]]int[[:>:]]",
    "(^|b)a($|c)", "(a|b)*(a|bc)", "a.*c|b.*a", "[a-z]+[0-9]?",
    "^[[:blank:]]*#[[:blank:]]*(if|else|define)[[:>:]]", "/\\*", "\\*/",
    "\\(a*\\)b\\1", "a\\{1,3\\}", "\\(a\\|b\\)*", "[[:space:]]+$",
    "(a|b)+\\1", "a[bc]?a", "((ab)?a)*", "(^a|b$)", "[^\\\n]*$",
    "[[:<:]](a|ab|abc|int|void|char|while|auto|const)[[:>:]]",
    "[[:<:]]a*", "[[:<:]]", "[[:<:]](abc)?", "[[:<:]][a-z]*b[[:>:]]"
};
int main(void)
{
    unsigned state=12345;
    unsigned long digest=2166136261UL;
    int p,n,mode,m,count=0;
    for(p=0;p<(int)(sizeof(patterns)/sizeof(*patterns));p++)for(mode=0;mode<4;mode++) {
        regex_t regex;
        int flags=(p>=26 && p<=28 ? 0 : REG_EXTENDED)|
            (mode&1 ? REG_ICASE : 0)|(mode&2 ? REG_NEWLINE : 0);
        int result=regcomp(&regex,patterns[p],flags);
        printf("compile %d/%d %d\n",p,mode,result);
        if(result)continue;
        for(n=0;n<180;n++) {
            char text[20];regmatch_t match[8];
            int length=n%19,eflags=(n%5==0?REG_NOTBOL:0)|(n%7==0?REG_NOTEOL:0);
            const char alphabet[]="aabci n_t\n#/*01\\";
            for(m=0;m<length;m++){state=state*1664525U+1013904223U;text[m]=alphabet[(state>>16)%(sizeof(alphabet)-1)];}
            text[length]=0;
            memset(match,0xff,sizeof(match));
            if(n%11==0){eflags|=REG_STARTEND;match[0].rm_so=length/3;match[0].rm_eo=length;}
            result=regexec(&regex,text,8,match,eflags);count++;
            digest=(digest^(unsigned)result)*16777619UL;
            if(!result)for(m=0;m<8;m++) {
                digest=(digest^(unsigned long)match[m].rm_so)*16777619UL;
                digest=(digest^(unsigned long)match[m].rm_eo)*16777619UL;
            }
        }
        regfree(&regex);
    }
    printf("cases=%d digest=%08lx\n",count,digest);
    return 0;
}
