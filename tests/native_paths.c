/* Human68k path regression checks; run in both A:\ and a subdirectory. */
#include "../compat.h"
#include <x68k/dos.h>
#include <errno.h>
#include <string.h>

int x68_script_active(void) { return 0; }

int main(int argc, char **argv)
{
    static const char *paths[]={".","./",".\\","/","A:/","A:\\"};
    char cwd[1024],raw[1024],*resolved;
    struct stat info;
    unsigned i;
    int errors=0,ret,saved;
    FILE *log;
    if(argc!=2 || !(log=fopen(argv[1],"w")))return 2;
    ret=_dos_curdir(0,raw);
    fprintf(log,"CURDIR=%d [%s]; getcwd=[%s]\n",ret,raw,getcwd(cwd,sizeof(cwd))?cwd:"FAIL");
    for(i=0;i<sizeof(paths)/sizeof(paths[0]);i++) {
        errno=0;ret=x68_stat(paths[i],&info);saved=errno;
        fprintf(log,"stat [%s]: %d errno=%d directory=%d\n",paths[i],ret,saved,ret==0&&S_ISDIR(info.st_mode));
        if(ret!=0 || !S_ISDIR(info.st_mode))errors++;
    }
    errno=0;resolved=x68_realpath(".",NULL);
    fprintf(log,"realpath [.]: [%s] errno=%d\n",resolved?resolved:"FAIL",errno);
    if(!resolved || strcmp(resolved,cwd))errors++;
    free(resolved);
    errno=0;ret=x68_stat("Z:/",&info);saved=errno;
    fprintf(log,"stat absent drive [Z:/]: %d errno=%d\n",ret,saved);
    if(ret==0)errors++;
    errno=0;ret=x68_stat("__no_such_dir__",&info);saved=errno;
    fprintf(log,"stat absent directory: %d errno=%d\n",ret,saved);
    if(ret==0)errors++;
    fprintf(log,"%s path checks; errors=%d\n",errors?"FAIL":"PASS",errors);
    fclose(log);
    return errors?1:0;
}
