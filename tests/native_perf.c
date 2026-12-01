/* Repeatable 68000/VRAM benchmark. Run under XM6, not run68x.
 * Link port/curses.c, port/text_vram.c, port/i18n.c; -Iport -Ibuild.
 * Argument is the log path. ONTIME has 10ms resolution. */
#include "curses.h"
#include <x68k/iocs.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned long ticks(void)
{
    struct iocs_time t=_iocs_ontime();
    return (unsigned long)t.day*8640000UL+(unsigned long)t.sec;
}
static void report(FILE *log,const char *name,int count,unsigned long start)
{
    unsigned long elapsed=ticks()-start;
    fprintf(log,"%s: %lu ms / %d operations\n",name,elapsed*10,count);
    fflush(log);
}
int main(int argc,char **argv)
{
    FILE *log;
    WINDOW *edit;
    unsigned long start;
    int x,y,n;
    if(argc!=2)return 2;
    log=fopen(argv[1],"w");if(!log)return 2;
    start=ticks();
    if(!initscr())return 3;
    edit=newwin(LINES,COLS,0,0);if(!edit)return 3;
    curs_set(0);
    report(log,"initialize",1,start);
    for(y=0;y<LINES;y++)for(x=0;x<COLS;x++)mvwaddch(edit,y,x,'A'+x%26);
    wrefresh(edit); /* warm caches */
    start=ticks();
    for(n=0;n<2;n++){wredrawln(edit,0,LINES);wrefresh(edit);}
    report(log,"full redraw",2,start);
    start=ticks();
    for(n=0;n<100;n++){wmove(edit,n%LINES,n%COLS);wrefresh(edit);}
    report(log,"cursor only",100,start);
    start=ticks();
    for(n=0;n<100;n++){mvwaddch(edit,10,20,'a'+n%26);wrefresh(edit);}
    report(log,"single cell",100,start);
    start=ticks();
    for(n=0;n<100;n++)doupdate();
    report(log,"unchanged update",100,start);
    start=ticks();
    for(n=0;n<200;n++)for(x=0;x<64;x++)
        mvwaddstr(edit,0,0,"\x93\xfa\x96\x7b\x8c\xea");
    wrefresh(edit);
    report(log,"buffer writes",12800,start);
    start=ticks();delwin(edit);endwin();report(log,"shutdown",1,start);
    fclose(log);return 0;
}
