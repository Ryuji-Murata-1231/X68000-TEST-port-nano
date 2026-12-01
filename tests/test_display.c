/* Check what is actually written before the next console read, without an
   Enter key or explicit refresh by the caller (nano's normal editing path). */
#include "curses.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int modes[6]={0,1,1,1,1,1};
static int pending=1,reads,probes;
static const char *required,*required_tail;
static long previous_size=-1;

int _dos_vernum(void) {return 0x36380302;}
int _dos_breakck(int flag)
{
    unsigned fn=(unsigned)flag>>8,mode=(unsigned)flag&255;
    if(flag==-1)return modes[0];
    assert(fn<6);
    return mode==255?modes[fn]:(modes[fn]=(int)mode);
}
void _dos_fnckeygt(int mode,char *buffer) {(void)mode;memset(buffer,0,712);}
void _dos_fnckeyst(int mode,const char *buffer) {(void)mode;(void)buffer;}
int _dos_c_curon(void) {return 0;}
int _dos_c_curoff(void) {return 0;}
static long output_size(void)
{
    FILE *f=fopen("test-results/displaycheck.log","rb");long size;
    assert(f);assert(!fseek(f,0,SEEK_END));size=ftell(f);fclose(f);return size;
}
int _dos_keysns(void)
{
    char output[32768];size_t size;FILE *f;
    assert(modes[0]==2);probes++;
    /* Do not fflush here: input must be preceded by a completed display. */
    f=fopen("test-results/displaycheck.log","rb");assert(f);
    size=fread(output,1,sizeof(output)-1,f);assert(!ferror(f));fclose(f);
    output[size]=0;
    if(required)assert(strstr(output,required));
    if(required_tail) {
        size_t len=strlen(required_tail);
        assert(size>=len && !memcmp(output+size-len,required_tail,len));
    }
    if(previous_size>=0)assert((long)size>previous_size);
    return pending;
}
int _dos_inkey(void) {reads++;return 'p';}

int main(void)
{
    WINDOW *edit;long size;
    assert(!getenv("NANO_KEYFILE"));assert(initscr());
    edit=newwin(3,30,1,0);assert(edit);
    waddstr(edit,"instant");required="instant";
    assert(wgetch(edit)=='p'); /* Must display BEFORE the next input. */

    nodelay(edit,true);pending=0;
    waddstr(edit,"-now");required="-now";
    assert(wgetch(edit)==ERR); /* Also refresh before a nonblocking read. */
    required=NULL;wmove(edit,2,3);required_tail="\033[4;4H";
    assert(wgetch(edit)==ERR); /* Cursor-only updates must be visible. */
    required_tail=NULL;size=output_size();
    assert(wgetch(edit)==ERR);assert(output_size()==size); /* no repaint */

    wmove(edit,1,0);waddstr(edit,"\x93\xfa\x96\x7b");
    required="\x93\xfa\x96\x7b";assert(wgetch(edit)==ERR);required=NULL;

    wmove(edit,2,0);waddstr(edit,"XYZ");wrefresh(edit);
    wmove(edit,2,2);waddch(edit,' ');wmove(edit,2,2);
    previous_size=output_size();required_tail="\033[4;3H";
    assert(wgetch(edit)==ERR); /* Visible deletion, without newline. */
    previous_size=output_size();wmove(edit,2,0);wclrtoeol(edit);
    required_tail="\033[4;1H";assert(wgetch(edit)==ERR);
    previous_size=output_size();werase(edit);
    required_tail="\033[2;1H";assert(wgetch(edit)==ERR);
    previous_size=-1;required_tail=NULL;
    /* The run68x/host stream path must retain all eight ANSI colors. */
    {
        int color;
        char expected[40];
        for(color=0;color<8;color++) {
            init_pair(color+1,color,-1);
            wattron(edit,COLOR_PAIR(color+1));
            mvwaddch(edit,0,0,'A'+color);
            wattroff(edit,COLOR_PAIR(color+1));
            snprintf(expected,sizeof(expected),"\033[0;%d;40m%c",30+color,'A'+color);
            required=expected;
            assert(wgetch(edit)==ERR);
        }
        init_pair(20,COLOR_WHITE,COLOR_RED);
        wattron(edit,COLOR_PAIR(20));mvwaddch(edit,0,0,'!');wattroff(edit,COLOR_PAIR(20));
        required="\033[0;37;41m!";assert(wgetch(edit)==ERR);
        required=NULL;
    }
    assert(reads==1 && probes==17);
    delwin(edit);endwin();
    puts("\nPASS immediate display, CP932, deletion, cursor, ANSI 8 colors and background");
    return 0;
}
