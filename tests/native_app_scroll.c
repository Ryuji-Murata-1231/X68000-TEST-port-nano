/* Compare complete nano sessions with identical scroll keys and input. */
#include <x68k/dos.h>
#include <x68k/iocs.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static unsigned long ticks(void)
{
    struct iocs_time t=_iocs_ontime();
    return (unsigned long)t.day*8640000UL+t.sec;
}
int main(int argc,char **argv)
{
    static union {uint32_t align;char bytes[1024];} env;
    static const char variables[]="NANO_KEYFILE=A:/SKEYS.BIN\0LANG=ja_JP\0HOME=A:/\0";
    static const char *names[]={"A:/SOLDNANO.X","A:/SNEWNANO.X"};
    struct dos_comline command;
    int only_new=argc>1 && !strcmp(argv[1],"new");
    FILE *log=fopen(argc>4?argv[4]:(only_new?"A:/SAPPNEW.LOG":"A:/SAPP.LOG"),"w");
    int version,scenario,n,result;
    if(!log)return 2;
    *(uint32_t *)env.bytes=sizeof(env.bytes);
    memcpy(env.bytes+4,variables,sizeof(variables));
    for(version=only_new?1:0;version<2;version++)for(scenario=0;scenario<2;scenario++) {
        unsigned long start;
        FILE *keys=fopen("A:/SKEYS.BIN","wb");if(!keys)return 2;
        if(scenario) {
            for(n=0;n<12;n++)fputs("\033=",keys);
            for(n=0;n<12;n++)fputs("\033-",keys);
        }
        fputc(24,keys);fclose(keys);
        snprintf(command.buffer,sizeof(command.buffer),"%s %s",
                argc>3?argv[3]:"-I",argc>2?argv[2]:"A:/SCROLL.C");
        command.len=strlen(command.buffer);
        start=ticks();result=_dos_loadexec(names[version],&command,env.bytes);
        fprintf(log,"%s %s: %lu ms, exit=%d\n",version?"new":"old",
                scenario?"12 down + 12 up":"open/exit",(ticks()-start)*10,result);
        fflush(log);
        if(result){fclose(log);return 1;}
    }
    fclose(log);return 0;
}
