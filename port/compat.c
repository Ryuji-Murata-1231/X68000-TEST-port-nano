/* Human68k adaptations, GPL-3.0-or-later. */
#include "../compat.h"
#include "curses.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <x68k/dos.h>
#include <pwd.h>
#include <fcntl.h>
#undef stat

int x68_stat(const char *path,struct stat *st)
{
    char cwd[1024];
    int result;
    /* Human68k FILES does not return an entry for ".", even in a
       subdirectory. Check the actual directory instead, retaining errors
       when it really no longer exists. The root is handled below. */
    if(path && (!strcmp(path,".") || !strcmp(path,"./") || !strcmp(path,".\\"))) {
        if(!getcwd(cwd,sizeof(cwd)))return -1;
        path=cwd;
    }
    result=stat(path,st);
    if(result<0 && path && *path) {
        /* FILES cannot find a directory entry for a drive's root. Verify it
           with CURDIR, rather than treating every drive letter as valid. */
        char root[1024];int drive=0;const char *p=path;
        if(isalpha((unsigned char)p[0]) && p[1]==':') {drive=toupper((unsigned char)p[0])-'A'+1;p+=2;}
        if((p[0]=='/'||p[0]=='\\') && p[1]==0 && _dos_curdir(drive,root)>=0) {
            memset(st,0,sizeof(*st));st->st_mode=S_IFDIR|0777;st->st_nlink=1;return 0;
        }
    }
    return result;
}

static int path_charlen(const char *p)
{
    unsigned a=(unsigned char)p[0],b;
    if((a>=0x81&&a<=0x9f)||(a>=0xe0&&a<=0xfc)) {
        b=(unsigned char)p[1];
        if((b>=0x40&&b<=0x7e)||(b>=0x80&&b<=0xfc))return 2;
    }
    return 1;
}
char *x68_backup_name(const char *path)
{
    size_t length=strlen(path);char *result=malloc(length+5),*p,*name,*dot=NULL;
    if(!result){errno=ENOMEM;return NULL;}
    strcpy(result,path);name=result;
    for(p=result;*p;p+=path_charlen(p)) {
        if(*p=='/'||*p=='\\'||*p==':'){name=p+1;dot=NULL;}
        else if(*p=='.')dot=p;
    }
    /* Keep the complete original name when it fits the 18-byte basename. */
    if(dot && strlen(name)<=18)*dot='_';
    else if(dot)*dot=0;
    strcat(result,".bak");return result;
}
int x68_mkstemps(char *path,int suffix)
{
    static unsigned long serial;
    static const char digits[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    size_t len=strlen(path);unsigned attempt;
    if(suffix<0 || len<(size_t)suffix+6 || memcmp(path+len-suffix-6,"XXXXXX",6)) {
        errno=EINVAL;return -1;
    }
    if(!serial)serial=(unsigned long)time(NULL);
    for(attempt=0;attempt<4096;attempt++) {
        unsigned long value=++serial;int i,fd;
        for(i=0;i<6;i++){path[len-suffix-6+i]=digits[value%36];value/=36;}
        fd=open(path,O_RDWR|O_CREAT|O_EXCL|O_BINARY,0600);
        if(fd>=0 || errno!=EEXIST)return fd;
    }
    errno=EEXIST;return -1;
}

int _stack_size=128*1024;
int _heap_size=256*1024;
unsigned long x68_process_id(void)
{
    extern char *_PSP;
    return (unsigned long)_PSP;
}
uid_t geteuid(void) {return 1;}
uid_t getuid(void) {return 1;}
int issetugid(void) {return 0;}
char *getlogin(void) {return NULL;}
struct passwd *getpwnam(const char *name) {(void)name;return NULL;}
struct passwd *getpwuid(uid_t uid) {(void)uid;return NULL;}
int __collate_load_error=1;
int __collate_range_cmp(int a,int b) {return a-b;}
int chmod(const char *path,mode_t mode)
{
    int attr=_dos_chmod(path,-1);
    if(attr<0){errno=ENOENT;return -1;}
    attr=(mode&S_IWUSR)?(attr&~1):(attr|1);
    if(_dos_chmod(path,attr)<0){errno=EACCES;return -1;}
    return 0;
}
int access(const char *path,int mode)
{
    struct stat st;
    if(x68_stat(path,&st)<0)return -1;
    if((mode&W_OK) && !(st.st_mode&S_IWUSR)){errno=EACCES;return -1;}
    return 0;
}
char *basename(char *path)
{
    char *p,*last;
    if(!path||!*path)return ".";
    p=path+strlen(path)-1;
    while(p>path && (*p=='/'||*p=='\\'))*p--=0;
    last=path;
    for(p=path;*p;p+=path_charlen(p))if(*p=='/'||*p=='\\'||*p==':')last=p+1;
    return *last?last:path;
}
char *dirname(char *path)
{
    char *p,*last=NULL;
    if(!path||!*path)return ".";
    p=path+strlen(path)-1;
    while(p>path && (*p=='/'||*p=='\\'))*p--=0;
    for(p=path;*p;p+=path_charlen(p))if(*p=='/'||*p=='\\')last=p;
    if(!last)return ".";
    if(last==path || (last==path+2 && path[1]==':'))last[1]=0;
    else *last=0;
    return path;
}

int x68_isatty(int fd)
{
    if(x68_script_active() && fd<=2)return 1;
    int info=_dos_ioctrlgt(fd);
    return info>=0 && (info&0x80)!=0;
}
int x68_sigaction(int sig,const struct sigaction *act,struct sigaction *old)
{
    void (*prev)(int);
    if(!act)return 0;
    prev=signal(sig,act->sa_handler);
    if(prev==SIG_ERR)return -1;
    if(old) {memset(old,0,sizeof(*old));old->sa_handler=prev;}
    return 0;
}
int x68_futimens(int fd,const struct timespec times[2])
{ (void)fd;(void)times;errno=ENOSYS;return -1; }

/* DOS paths have drive prefixes and no symbolic links. Resolve dot segments
 * lexically after establishing an existing file/directory. */
char *x68_realpath(const char *path,char *resolved)
{
    char cwd[1024],full[2048],result[2048];
    char *p,*part; size_t used=0; struct stat st;
    if(!path || !*path){errno=ENOENT;return NULL;}
    if(x68_stat(path,&st)<0)return NULL;
    if(!getcwd(cwd,sizeof(cwd)))return NULL;
    if(isalpha((unsigned char)path[0]) && path[1]==':') {
        if(path[2]!='/' && path[2]!='\\') {errno=ENOTSUP;return NULL;}
        snprintf(full,sizeof(full),"%s",path);
    } else if(path[0]=='/' || path[0]=='\\')
        snprintf(full,sizeof(full),"%.2s%s",cwd,path);
    else snprintf(full,sizeof(full),"%s/%s",cwd,path);
    for(p=full;*p;p+=path_charlen(p))if(*p=='\\')*p='/';
    if(full[1]==':'){result[0]=full[0];result[1]=':';used=2;p=full+2;}else p=full;
    result[used++]='/';result[used]=0;
    while((part=strsep(&p,"/"))) {
        if(!*part || !strcmp(part,"."))continue;
        if(!strcmp(part,"..")) {
            if(used>3){if(result[used-1]=='/')used--;while(used>3&&result[used-1]!='/')used--;}
        } else {
            size_t n=strlen(part);
            if(used+n+2>=sizeof(result)){errno=ENAMETOOLONG;return NULL;}
            memcpy(result+used,part,n);used+=n;result[used++]='/';
        }
        result[used]=0;
    }
    if(used>3)result[--used]=0;
    if(!resolved)resolved=malloc(used+1);
    if(resolved)memcpy(resolved,result,used+1);
    return resolved;
}
