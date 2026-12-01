/* Exercise the actual curses backend against Human68k's BREAKCK contract.
   Unlike NANO_KEYFILE integration tests, this uses the console input path. */
#include "curses.h"
#include "libintl.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int modes[6]={0,1,0,1,0,1};
static const int original[6]={0,1,0,1,0,1};
static int key_reads,key_saves,key_restores;
static int version=0x0302;
static unsigned char definitions[712],original_definitions[712];
static int key_updates;

int _dos_vernum(void) {return 0x36380000|version;}
int _dos_breakck(int flag)
{
    unsigned function=(unsigned)flag>>8,mode=(unsigned)flag&255;
    if(flag==-1)return modes[0];
    assert(function<6 && (function==0 || version>=0x0300));
    if(mode==255)return modes[function];
    assert(mode<=(function==0?2:1));
    return modes[function]=(int)mode; /* DOS returns the NEW mode. */
}
void _dos_fnckeygt(int mode,char *buffer)
{assert(mode==0);memcpy(buffer,definitions,712);key_saves++;}
void _dos_fnckeyst(int mode,const char *buffer)
{
    assert(mode>=0 && mode<=32);
    if(mode==0) {memcpy(definitions,buffer,712);key_restores++;}
    else if(mode<=20) {memcpy(definitions+(mode-1)*32,buffer,32);key_updates++;}
    else memcpy(definitions+640+(mode-21)*6,buffer,6);
}
int _dos_c_curon(void) {return 0;}
int _dos_c_curoff(void) {return 0;}
int _dos_keysns(void)
{
    /* KEY SNS is one of the calls that aborts even in BREAKCK mode 0. */
    assert(modes[0]==2);
    if(version>=0x0300)assert(modes[1]==0);
    return -1;
}
int _dos_inkey(void) {key_reads++;return 3;}

static void assert_raw(void)
{
    unsigned i;
    assert(modes[0]==2);
    if(version>=0x0300)for(i=1;i<6;i++)assert(modes[i]==0);
    assert(wgetch(stdscr)==3);
}
static void assert_restored(void)
{
    assert(!memcmp(modes,original,sizeof(modes)));
    assert(!memcmp(definitions,original_definitions,712));
}

static void environment(const char *name,const char *value)
{
#ifdef _WIN32
    assert(_putenv_s(name,value)==0);
#else
    assert(setenv(name,value,1)==0);
#endif
}

static void assert_function(int number,const char *label)
{
    static const char *const inputs[]={"\033OP","\033OQ","\033OR","\033OS","\033[15~",
        "\033[17~","\033[18~","\033[19~","\033[20~","\033[21~"};
    const unsigned char *definition=definitions+(number-1)*32;
    size_t length=strlen(label),i;
    assert(length<=7 && definition[0]==0xfe);
    assert(!memcmp(definition+1,label,length));
    for(i=length;i<7;i++)assert(definition[1+i]==' ');
    /* Only the original input sequence is returned when the key is pressed. */
    assert(!strcmp((const char *)definition+8,inputs[number-1]));
    assert(!memcmp(definitions+320,original_definitions+320,320)); /* Shift+F keys */
}

static void check_labels(void)
{
    const char *tags[]={"Help","Exit","Write Out","Justify","Read File","Where Is",
                        "Prev Page","Next Page","Cut","Paste"};
    const char *english[]={"Help","Exit","Save","Reflow","Read","Search","PgUp","PgDn","Cut","Paste"};
    const char *help[]={"Close","Close",NULL,NULL,NULL,"Where Is","Prev Page","Next Page",NULL,NULL};
    const char *japanese[]={"\203\167\203\213\203\166","\217\111\227\271","\225\333\221\266",
        "\220\256\214\140","\223\307\215\236","\214\237\215\365","\221\117\225\305",
        "\216\237\225\305","\220\330\216\346","\223\134\225\164"};
    int i,before;
    for(i=1;i<=10;i++)assert_function(i,"");
    x68_set_function_labels(tags);
    for(i=0;i<10;i++)assert_function(i+1,english[i]);
    before=key_updates;x68_set_function_labels(tags);assert(key_updates==before);
    x68_set_function_labels(help);
    assert_function(1,"Close");assert_function(2,"Close");assert_function(3,"");
    environment("LANG","ja_JP");textdomain("nano");
    x68_set_function_labels(tags);
    for(i=0;i<10;i++)assert_function(i+1,japanese[i]);
    /* A double-width character must not straddle the end of the label. */
    tags[0]="\223\372\226\173\214\352\225\266"; /* Japanese, eight columns */
    x68_set_function_labels(tags);
    assert_function(1,"\223\372\226\173\214\352");
    tags[0]="Help";x68_set_function_labels(tags);
}

int main(void)
{
    assert(!getenv("NANO_KEYFILE"));
    memset(definitions,0x5a,sizeof(definitions));
    memcpy(original_definitions,definitions,sizeof(definitions));
    environment("LANG","C");environment("LANGUAGE","");
    environment("LC_ALL","");environment("LC_MESSAGES","");textdomain("nano");
    assert(initscr());assert_raw();check_labels();
    raw();raw();assert_raw(); /* Must not replace the original snapshot. */
    endwin();assert_restored();
    endwin();assert_restored();
    raw();assert_raw();endwin();assert_restored();
    doupdate();assert_raw();endwin();assert_restored(); /* resize redraw */
    version=0x020f;raw();assert_raw();endwin();assert_restored();
    assert(key_saves==4 && key_restores==4 && key_reads==5);
    puts("\nPASS console BREAKCK, Ctrl+C, Human68k 2, F-key labels/input, CP932, full restoration");
    return 0;
}
