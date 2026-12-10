/* Run under XM6, linked with curses.c, text_vram.c and i18n.c. */
#include "curses.h"
#ifdef X68_SCROLL_DIAGNOSTICS
#include "text_vram.h"
#endif
#include <x68k/iocs.h>
#include <x68k/dos.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static unsigned char original[4][131072],rendered[4][131072];
static unsigned long ticks(void)
{
    struct iocs_time t=_iocs_ontime();
    return (unsigned long)t.day*8640000UL+t.sec;
}
static void capture(unsigned char image[4][131072])
{
    int p,stack=_dos_super(0);
    for(p=0;p<4;p++)memcpy(image[p],(const void *)(0xe00000UL+p*0x20000UL),131072);
    if(stack>=0)_dos_super(stack);
}
static void row(WINDOW *w,int y,int serial)
{
    int x;
    wattron(w,COLOR_PAIR(serial%8+1));
    for(x=0;x<COLS;x++)mvwaddch(w,y,x,'!'+(serial*3+x)%90);
    mvwaddstr(w,y,8,"\x93\xfa\x96\x7b scroll");
    wattroff(w,COLOR_PAIR(serial%8+1));
}
int main(int argc,char **argv)
{
    static const int counts[]={1,-1,3};
    FILE *log;
    WINDOW *w;
    unsigned long origin,start;
    unsigned short r21;
    int i,n,y,p,errors=0,stack;
    const char *mode=getenv("NANO_COLORS");
    int used_planes=mode && !strcmp(mode,"4")?2:3;
    if(argc!=2 || !(log=fopen(argv[1],"w")))return 2;
    if(!initscr())return 2;
    curs_set(0);w=newwin(26,COLS,1,0);if(!w)return 2;
    for(i=1;i<=8;i++)init_pair(i,i-1,8-i);
    for(y=0;y<26;y++)row(w,y,y);
    wrefresh(w);
    origin=(unsigned)_iocs_b_lpeek((void *)0x948)&0x1ffff;
    r21=(unsigned short)_iocs_b_wpeek((void *)0xe8002a);
    capture(original);
#ifdef X68_SCROLL_DIAGNOSTICS
    start=ticks();
    for(n=0;n<8;n++){x68_text_frame_begin();x68_text_frame_end(0,0,false);}
    fprintf(log,"frame only: %lu ms / 8\n",(ticks()-start)*10);fflush(log);
    start=ticks();
    for(n=0;n<8;n++){x68_text_frame_begin();x68_text_scroll(1,26,1);x68_text_frame_end(0,0,false);}
    fprintf(log,"renderer copy: %lu ms / 8\n",(ticks()-start)*10);fflush(log);
    if(origin==0) {
        start=ticks();
        for(n=0;n<8;n++) {
            x68_text_frame_begin();_iocs_txrascpy(0x0804,100,7);x68_text_frame_end(0,0,false);
        }
        fprintf(log,"raw IOCS copy: %lu ms / 8\n",(ticks()-start)*10);fflush(log);
    }
    wredrawln(w,0,26);wrefresh(w);
#endif
    for(i=0;i<3;i++) {
        int shift=counts[i];
        start=ticks();
        for(n=0;n<8;n++) {
            wscrl(w,shift);
            for(y=0;y<(shift<0?-shift:shift);y++)
                row(w,shift>0?26-shift+y:y,40+i*8+n+y);
            wrefresh(w);
        }
        fprintf(log,"scroll %+d: %lu ms / 8 operations\n",shift,(ticks()-start)*10);
        fflush(log);
        capture(rendered);
        wredrawln(w,0,26);wrefresh(w);
        stack=_dos_super(0);
        for(p=0;p<4;p++)
            if(memcmp(rendered[p],(const void *)(0xe00000UL+p*0x20000UL),131072))errors++;
        if(stack>=0)_dos_super(stack);
        for(p=0;p<4;p++)for(n=0;n<131072;n++) {
            unsigned relative=(n-origin)&0x1ffff;
            if((p>=used_planes || relative/128<16 || relative/128>=432 || relative%128>=(unsigned)COLS)
               && rendered[p][n]!=original[p][n])errors++;
        }
        if((unsigned short)_iocs_b_wpeek((void *)0xe8002a)!=r21)errors++;
        fprintf(log,"%s reference repaint, fixed rows, hidden margin, plane 3, R21; errors=%d\n",
                errors?"FAIL":"PASS",errors);fflush(log);
    }
    delwin(w);endwin();fclose(log);return errors?1:0;
}
