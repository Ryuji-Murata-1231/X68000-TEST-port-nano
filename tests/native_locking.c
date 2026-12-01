/* Human68k/XM6 only. Requires fresh A:/LCKQA, A:/LCNANO.X, A:/LKEY.BIN.
 * All files belong to this test; the caller's cwd/configuration are unchanged. */
#include <x68k/dos.h>
#include "lockname.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int put(const char *name, const char *data)
{
    FILE *file=fopen(name,"wb");
    if (!file) return 0;
    if (fputs(data,file)<0) {fclose(file);return 0;}
    return fclose(file)==0;
}

int main(void)
{
    static union {uint32_t align;char bytes[1024];} env;
    static const char variables[]="NANO_KEYFILE=A:/LKEY.BIN\0LANG=C\0HOME=A:/\0";
    static const char *names[]={"sample.c","abcdefghijklmnopqr.cpp","\x83\x5c.c"};
    FILE *log=fopen("A:/LLOCK.LOG","w");
    struct dos_comline command;
    int test,failures=0;
    if (!log) return 2;
    *(uint32_t *)env.bytes=sizeof(env.bytes);
    memcpy(env.bytes+4,variables,sizeof(variables));
    for (test=0;test<3;test++) {
        char target[128],data[1024];
        char *lock;
        FILE *file;
        int result,pass;
        sprintf(target,"A:/LCKQA/%s",names[test]);
        lock=x68_lock_name(target);
        if (!lock || !put(target,"original\n") || !put("A:/LKEY.BIN","X")) return 2;
        sprintf(command.buffer,"-I -G %s",target);command.len=strlen(command.buffer);
        result=_dos_loadexec("A:/LCNANO.X",&command,env.bytes);
        file=fopen(lock,"rb");
        pass=result==3 && file!=NULL;
        if (file) {pass &= fread(data,1,sizeof(data),file)==sizeof(data);fclose(file);}
        if (pass) pass=data[0]=='b' && data[1]=='0' && (unsigned char)data[1007]==0x55;
        fprintf(log,"case %d create/header/modified %s: %s (exit=%d)\n",test,lock,pass?"PASS":"FAIL",result);
        fflush(log);
        if (!pass) failures++;
        if (!put("A:/LKEY.BIN","y\030")) return 2;
        result=_dos_loadexec("A:/LCNANO.X",&command,env.bytes);
        file=fopen(lock,"rb");
        pass=result==0 && file==NULL;
        if (file) fclose(file);
        fprintf(log,"case %d accept-existing/cleanup: %s (exit=%d)\n",test,pass?"PASS":"FAIL",result);
        fflush(log);
        if (!pass) failures++;
        free(lock);
    }
    fclose(log);
    return failures?1:0;
}
