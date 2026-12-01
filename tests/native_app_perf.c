/* Time real nano processes with isolated environment/recorded key events.
 * Run only in Human68k/XM6, with OLDNANO.X and NEWNANO.X on A:. */
#include <x68k/dos.h>
#include <x68k/iocs.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static unsigned long ticks(void)
{
    struct iocs_time t=_iocs_ontime();
    return (unsigned long)t.day*8640000UL+(unsigned long)t.sec;
}
int main(int argc,char **argv)
{
    static union {uint32_t align;char bytes[1024];} env;
    static const char variables[]="NANO_KEYFILE=A:/PERFKEY.BIN\0LANG=ja_JP\0HOME=A:/\0";
    static const char *names[]={"A:/OLDNANO.X","A:/NEWNANO.X"};
    struct dos_comline command;
    int only_new=argc>1;
    FILE *log=fopen(only_new?"A:/PERFGOOD.LOG":"A:/PERFAPP.LOG","w");
    int version,scenario,n,result;
    if(!log)return 2;
    (void)argv;
    *(uint32_t *)env.bytes=sizeof(env.bytes);
    memcpy(env.bytes+4,variables,sizeof(variables));
    for(version=only_new?1:0;version<2;version++)for(scenario=0;scenario<3;scenario++) {
        unsigned long start;
        FILE *keys=fopen("A:/PERFKEY.BIN","wb");
        if(!keys)return 2;
        if(scenario==1)for(n=0;n<20;n++)fputs("\033[C\033[D",keys);
        if(scenario==2)for(n=0;n<(only_new?1:20);n++)fputs("a\b",keys);
        fputc(24,keys);
        if(scenario==2)fputc('n',keys);
        fclose(keys);
        strcpy(command.buffer,"-I A:/PERFSRC.C");command.len=strlen(command.buffer);
        start=ticks();result=_dos_loadexec(names[version],&command,env.bytes);
        fprintf(log,"%s %s: %lu ms, exit=%d\n",version?"new":"old",
            scenario==0?"open/exit":scenario==1?"40 cursor moves":only_new?"1 insert/delete pair":"20 insert/delete pairs",
            (ticks()-start)*10,result);fflush(log);
        if(result!=0){fclose(log);return 1;}
    }
    fclose(log);return 0;
}
