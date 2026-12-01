/* Naming audit using unmodified production sources and objects.
 * Link --wrap=main/open/x68_stat/x68_mkstemps/statusbar/statusline/
 * warn_and_briefly_pause/ask_user. Requires fresh A:/NAMEQA/{HOME,TMP,BKS}.
 * Only the source fixture and audit log are written; generated backup,
 * emergency, and temporary names are captured before their creation. */
#include "prototypes.h"
#include <x68k/dos.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <string.h>

static FILE *audit_log;
static const char *context;
static unsigned reports;
extern int __real_open(const char *,int,...);
extern int __real_x68_mkstemps(char *,int);
extern void emergency_save(const char *filename);
extern bool make_backup_of(char *realname,struct stat fileinfo);
extern int __real_x68_stat(const char *,struct stat *);
static bool simulate_collision;

int __wrap_x68_stat(const char *name,struct stat *info)
{
    if(simulate_collision && !strcmp(name,"A:/NAMEQA/EDIT.C.save")) {
        simulate_collision=FALSE;
        memset(info,0,sizeof(*info));info->st_mode=S_IFREG|0600;
        return 0;
    }
    return __real_x68_stat(name,info);
}

static void report(const char *name)
{
    struct dos_nameckbuf parsed;
    int result;
    memset(&parsed,0,sizeof(parsed));
    result=_dos_nameck(name,&parsed);
    fprintf(audit_log,"%02u %s\n  candidate=%s\n  NAMECK=%d",++reports,context,name,result);
    if(result>=0) {
        char parent[100];
        struct stat info;
        size_t length;
        snprintf(parent,sizeof(parent),"%.2s%s",parsed.drive,parsed.path);
        length=strlen(parent);
        while(length>3 && (parent[length-1]=='/' || parent[length-1]=='\\'))parent[--length]=0;
        fprintf(audit_log," name=%s ext=%s parent=%s parent_exists=%d",parsed.name,parsed.ext,parent,
                stat(parent,&info)==0 && S_ISDIR(info.st_mode));
    }
    fputc('\n',audit_log);
    fflush(audit_log);
}

int __wrap_open(const char *path,int flags,...)
{
    int mode=0;
    if(flags&O_CREAT) {
        va_list ap;
        va_start(ap,flags);mode=va_arg(ap,int);va_end(ap);
        if(context) {report(path);errno=EACCES;return -1;}
    }
    return __real_open(path,flags,mode);
}

int __wrap_x68_mkstemps(char *path,int suffix)
{
    char candidate[1024];
    size_t length=strlen(path);
    if(!context)return __real_x68_mkstemps(path,suffix);
    if(length>=sizeof(candidate) || suffix<0 || length<(size_t)suffix+6)return -1;
    strcpy(candidate,path);
    memcpy(candidate+length-suffix-6,"000001",6);
    report(candidate);
    errno=EACCES;
    return -1;
}

void __wrap_statusbar(const char *msg) {(void)msg;}
void __wrap_statusline(message_type importance,const char *msg,...)
{(void)importance;(void)msg;}
void __wrap_warn_and_briefly_pause(const char *msg) {(void)msg;}
int __wrap_ask_user(bool withall,const char *question)
{(void)withall;(void)question;return 0;}

static void named(const char *label,char *name)
{
    context=label;report(name);free(name);context=NULL;
}

static void temp(const char *label,const char *filename)
{
    FILE *stream;
    char *result;
    openfile->filename=mallocstrcpy(openfile->filename,filename);
    context=label;
    result=safe_tempfile(&stream);
    context=NULL;
    if(result) {fclose(stream);free(result);}
}

int __wrap_main(void)
{
    struct stat info;
    FILE *fixture;
    char *name;
    audit_log=fopen("A:/NAMEAUD.LOG","wb");
    if(!audit_log)return 2;
    make_new_buffer();
    setenv("TMPDIR","A:/NAMEQA/TMP",1);
    setenv("HOME","A:/NAMEQA/HOME",1);
    fixture=fopen("A:/NAMEQA/EDIT.C","wb");
    if(!fixture)return 2;
    fputs("original\n",fixture);fclose(fixture);
    if(stat("A:/NAMEQA/EDIT.C",&info)<0)return 2;
    {
        struct stat check;
        int bare=stat("A:/NAMEQA/TMP",&check);
        int slash=stat("A:/NAMEQA/TMP/",&check);
        char *writable=check_writable_directory("A:/NAMEQA/TMP");
        fprintf(audit_log,"TMPDIR=%s; stat_without_slash=%d; stat_with_slash=%d; accepted_by_tempdir_check=%d\n",
                getenv("TMPDIR"),bare,slash,writable!=NULL);
        free(writable);
    }

    context="emergency named buffer";
    emergency_save("A:/NAMEQA/EDIT.C");context=NULL;
    context="emergency unnamed buffer";
    emergency_save("");context=NULL;

    simulate_collision=TRUE;
    named("emergency collision suffix",get_next_filename("A:/NAMEQA/EDIT.C",".save"));
    backup_dir=copy_of("A:/NAMEQA/BKS/");
    context="backup directory (-C), first attempt then HOME fallback";
    make_backup_of("A:/NAMEQA/EDIT.C",info);context=NULL;
    free(backup_dir);backup_dir=NULL;
    context="normal backup forced failure then HOME fallback";
    make_backup_of("A:/NAMEQA/EDIT.C",info);context=NULL;
    fixture=fopen("A:/NAMEQA/ABCDEFGHIJKLMNOPQR","wb");
    if(!fixture)return 2;
    fputs("original\n",fixture);fclose(fixture);
    context="maximum no-extension backup forced failure then HOME fallback";
    make_backup_of("A:/NAMEQA/ABCDEFGHIJKLMNOPQR",info);context=NULL;
    fixture=fopen("A:/NAMEQA/PLAIN","wb");
    if(!fixture)return 2;
    fputs("original\n",fixture);fclose(fixture);
    context="short no-extension backup forced failure then HOME fallback";
    make_backup_of("A:/NAMEQA/PLAIN",info);context=NULL;

    named("normal short backup",x68_backup_name("A:/NAMEQA/EDIT.C"));
    named("normal maximum-length backup",x68_backup_name("A:/NAMEQA/abcdefghijklmnopqr.cpp"));
    named("lock",x68_lock_name("A:/NAMEQA/EDIT.C"));
    name=copy_of("A:/NAMEQA/HOME/etc/nano_history");named("search history",name);
    named("position history",copy_of("A:/NAMEQA/HOME/etc/filepos_history"));

    temp("temporary from normal extension","A:/NAMEQA/EDIT.C");
    temp("temporary from forward-slash dotted directory","A:/NAMEQA/DIR.OLD/DOC");
    named("valid source path using backslashes",copy_of("A:\\NAMEQA\\DIR.OLD\\DOC"));
    temp("temporary from backslash dotted directory","A:\\NAMEQA\\DIR.OLD\\DOC");
    fprintf(audit_log,"reports=%u; write attempts were blocked by the audit harness\n",reports);
    fclose(audit_log);
    return 0;
}
