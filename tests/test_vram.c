/* Exercise the actual renderer against mapped text planes and IOCS mocks. */
#include "text_vram.h"
#include "curses.h"
#include <x68k/iocs.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

volatile unsigned char x68_test_vram[4][131072];
volatile unsigned short x68_test_r21=0x3ff;
static unsigned short palette[16],original[16];
static unsigned origin=0x1ff80;
static int supervisor,palette_writes,font_reads,cursor_x,cursor_y,frames;
static int raster_calls;
static unsigned stores;
void x68_test_store(int plane,unsigned long offset,unsigned value,int size)
{
    assert(supervisor && !(x68_test_r21&0x200));
    assert(size==1 || value==0);
    stores++;
    for(int p=0;p<4;p++)
        if((x68_test_r21&0x100)?(x68_test_r21&(0x10<<p)):(p==plane))
            for(int i=0;i<size;i++)x68_test_vram[p][offset+i]=(unsigned char)value;
}
extern unsigned x68_test_draws;
extern unsigned x68_test_staged_rows;
extern unsigned x68_test_compared_rows;
static unsigned rom=0x10870318;
int _iocs_romver(void) {return (int)rom;}
int _dos_super(int stack)
{
    if(stack==0){assert(!supervisor);supervisor=1;frames++;return 1234;}
    assert(stack==1234 && supervisor);supervisor=0;return 0;
}
int _iocs_tpalet2(int code,int color)
{
    assert(code>=0 && code<16);
    if(color==-1)return palette[code];
    palette_writes++;palette[code]=(unsigned short)color;return 0;
}
int _iocs_b_lpeek(const void *address) {assert(address==(const void *)0x948);return origin;}
void _iocs_b_curoff(void) {}
void _iocs_b_curon(void) {}
void _iocs_txrascpy(int packed,int count,int mode)
{
    int source=(packed>>8)&255,destination=packed&255;
    int direction=(mode&0xff00)?-1:1,p;
    assert(supervisor && ((mode&255)==7 || (mode&255)==3));raster_calls++;
    while(count--) {
        for(p=0;p<4;p++)if(mode&(1<<p))memcpy((void *)(x68_test_vram[p]+destination*512),
                              (const void *)(x68_test_vram[p]+source*512),512);
        source+=direction;destination+=direction;
    }
    x68_test_r21=mode&15; /* IOCS may leave plane selection changed. */
}
int _iocs_b_locate(int x,int y) {assert(!supervisor);cursor_x=x;cursor_y=y;return 0;}
int _iocs_fntget(int size,int code,struct iocs_fntbuf *font)
{
    int row;
    assert(size==8);font_reads++;
    font->xl=code<256?8:16;font->yl=16;
    for(row=0;row<16;row++) {
        if(code<256)font->buffer[row]=(code==' ')?0:code=='A'?0x81:(code^row*13);
        else {font->buffer[row*2]=0x81;font->buffer[row*2+1]=0x42;}
    }
    return 0;
}
int _dos_vernum(void) {return 0x0302;}
int _dos_breakck(int mode) {(void)mode;return 0;}
void _dos_fnckeygt(int mode,char *buffer) {(void)mode;memset(buffer,0,712);}
void _dos_fnckeyst(int mode,const char *buffer) {(void)mode;(void)buffer;}
int _dos_c_curon(void) {return 0;}
int _dos_c_curoff(void) {return 0;}
int _dos_keysns(void) {return 0;}
int _dos_inkey(void) {return 0;}

static unsigned pixel(int x,int y)
{
    unsigned offset=(origin+y*128+x/8)&0x1ffff,result=0;
    int p;
    for(p=0;p<4;p++)if(x68_test_vram[p][offset]&(128>>(x&7)))result|=1<<p;
    return result;
}
static void check_color(int fg,int bg)
{
    /* GRB5 + intensity bit, independently check RGB rather than plane IDs. */
    static const unsigned short rgb[8]={0,0x07c0,0xf800,0xffc0,0x003e,0x07fe,0xf83e,0xfffe};
    assert(palette[pixel(0,0)]==rgb[fg]);
    assert(palette[pixel(1,0)]==rgb[bg]);
    assert(palette[pixel(7,15)]==rgb[fg]);
}

static void four_color_checks(void)
{
    static unsigned char before[4][131072];
    static const unsigned map[8]={0,2,1,2,1,3,1,3};
    static const unsigned starts[]={0,0x1ffff};
    putenv("NANO_COLORS=4");
    for(unsigned trial=0;trial<2;trial++) {
        origin=starts[trial];
        assert(x68_text_begin(96,8));
        memset((void *)x68_test_vram[2],0x5a,131072);
        memset((void *)x68_test_vram[3],0xa5,131072);
        x68_text_frame_begin();
        for(unsigned fg=0;fg<8;fg++)for(unsigned bg=0;bg<8;bg++)
            for(int bold=0;bold<2;bold++) {
                unsigned fore=map[fg],back=map[bg];
                if(fg!=bg && fore==back)fore=back==3?0:3;
                x68_text_draw(0,0,'A',fg,bg,bold);
                for(int y=0;y<16;y++)for(int x=0;x<8;x++) {
                    unsigned ink=((bold?0xc1:0x81)&(128>>x))!=0;
                    /* Test plane 2/3 retention independently of low colors. */
                    unsigned low=pixel(x,y)&3;
                    assert(low==(ink?fore:back));
                }
            }
        x68_text_frame_end(0,0,false);
        for(int x=0;x<131072;x++) {
            assert(x68_test_vram[2][x]==0x5a);
            assert(x68_test_vram[3][x]==0xa5);
        }
        for(int n=-1;n<=1;n+=2) {
            for(int p=0;p<2;p++)for(int x=0;x<131072;x++)
                x68_test_vram[p][x]=(x/128+p*23)&255;
            memcpy(before,(const void *)x68_test_vram,sizeof(before));
            x68_text_frame_begin();
            assert(x68_text_scroll(1,6,n));
            x68_text_frame_end(0,0,false);
            for(int p=0;p<4;p++)for(unsigned x=0;x<131072;x++) {
                unsigned relative=(x-origin)&0x1ffff;
                int row=relative/2048;
                bool moved=p<2 && (n>0?(row>=1 && row<6):(row>=2 && row<7))
                           && relative%128<96;
                unsigned from=moved?(x+n*2048)&0x1ffff:x;
                assert(x68_test_vram[p][x]==before[p][from]);
            }
        }
        x68_text_end();
        assert(!memcmp(palette,original,sizeof(palette)));
    }
    putenv("NANO_COLORS=8");
    assert(x68_text_begin(96,8));
    x68_text_frame_begin();
    x68_text_draw(0,0,'A',COLOR_RED,COLOR_BLACK,false);
    x68_text_frame_end(0,0,false);
    assert(pixel(0,0)==4);
    x68_text_end();
}

static void backend_scroll_widths(void)
{
    static unsigned char before[4][131072];
    static const struct {int width; unsigned start;} cases[]={
        {20,0},{80,0},{81,0},{96,0},{128,0},
        /* Copies with disjoint source and destination can straddle offset
           zero even when each individual hardware transfer fits. */
        {96,0x1e000},{96,0x1f000},{81,0x1f800}
    };
    static const int shifts[]={1,-1,2,-2,3,-3,4,-4,5,-5};
    for(size_t w=0;w<sizeof(cases)/sizeof(*cases);w++) {
        int width=cases[w].width;
        origin=cases[w].start;
        assert(x68_text_begin(width,8));
        for(size_t s=0;s<sizeof(shifts)/sizeof(*shifts);s++) {
            int n=shifts[s],first=n>0?16:(1-n)*16,last=n>0?(7-n)*16:112;
            unsigned dest=(origin+first*128)&0x1ffff;
            unsigned src=(dest+n*2048)&0x1ffff;
            unsigned bytes=(last-first)*128;
            int raster_before=raster_calls;
            int hardware=width>=64 && src+bytes<=0x20000 && dest+bytes<=0x20000;
            int p,i;
            for(p=0;p<4;p++)for(i=0;i<131072;i++)
                before[p][i]=x68_test_vram[p][i]=(unsigned char)((i*7)^(i>>5)^(i>>10)^(p*67));
            x68_text_frame_begin();assert(x68_text_scroll(1,6,n));
            x68_text_frame_end(0,0,false);
            assert(raster_calls==raster_before+hardware);
            for(p=0;p<4;p++)for(i=0;i<131072;i++) {
                int relative=(i-origin)&0x1ffff;
                int source=p<3 && relative/128>=first && relative/128<last && relative%128<width
                    ? (i+n*2048)&0x1ffff : i;
                assert(x68_test_vram[p][i]==before[p][source]);
            }
        }
        x68_text_end();assert(!memcmp(palette,original,sizeof(palette)));
    }
}

static void scroll_checks(unsigned start)
{
    static unsigned char before[4][131072],result[4][131072];
    WINDOW *edit;
    int y,x,n,p,step,hardware;
    static const int shifts[]={1,-1,3,-3,1};
    origin=start;raw();curs_set(0);
    edit=newwin(8,COLS,2,0);assert(edit);
    for(p=1;p<=8;p++)init_pair(p,p-1,8-p);
    for(y=0;y<8;y++)for(x=0;x<COLS;x++)
        mvwaddch(edit,y,x,('B'+(x+y)%24)|COLOR_PAIR(y+1));
    mvwaddstr(edit,2,10,"\x93\xfa\x96\x7b");wrefresh(edit);
    {
        WINDOW *status=newwin(1,COLS,0,0);assert(status);
        waddstr(status,"ready");wrefresh(status);
        unsigned staged=x68_test_staged_rows;
        wmove(edit,2,4);wrefresh(edit);
        assert(x68_test_staged_rows==staged);
        delwin(status);
    }
    for(step=0;step<5;step++) {
        unsigned draws=x68_test_draws;
        unsigned staged=x68_test_staged_rows;
        unsigned compared=x68_test_compared_rows;
        n=shifts[step];hardware=raster_calls;
        memcpy(before,(const void *)x68_test_vram,sizeof(before));
        if(step==1) {
            mvwaddch(edit,5,40,'Q');
            wnoutrefresh(edit); /* Changed source row not yet displayed. */
        }
        wscrl(edit,n);
        if(step==4) { /* two queued scrolls, edits, and a popup before update */
            wnoutrefresh(edit);
            WINDOW *popup=newwin(1,8,4,0);assert(popup);
            waddstr(popup,"popup");wnoutrefresh(popup);delwin(popup);
            wscrl(edit,1);
        }
        y=n>0?7:0;mvwaddstr(edit,y,0,"\x93\xfa new row");
        mvwaddch(edit,3,30,'Z'|COLOR_PAIR(step+1));
        wnoutrefresh(edit);
        if(step==2)wredrawln(edit,2,1); /* Explicit repaint after queuing. */
        if(step==3) {
            WINDOW *popup=newwin(1,8,4,0);assert(popup);
            waddstr(popup,"overlay");wnoutrefresh(popup);
            wnoutrefresh(edit);delwin(popup);
        }
        if(step==0)assert(x68_test_staged_rows==staged+2);
        assert(!memcmp(before,(const void *)x68_test_vram,sizeof(before)));
        doupdate();
        if(step<2)assert(x68_test_draws-draws<=(unsigned)COLS+2);
        if(step==0)assert(x68_test_compared_rows-compared<=2);
        /* Small row-aligned origins use IOCS; wrapped/nonaligned ones copy. */
        if((start==0 || start==0x1fe00) && step!=2 && step!=4)assert(raster_calls==hardware+1);
        else assert(raster_calls==hardware);
        assert(!supervisor && x68_test_r21==0x3ff);
        memcpy(result,(const void *)x68_test_vram,sizeof(result));
        wredrawln(edit,0,8);wrefresh(edit);
        assert(!memcmp(result,(const void *)x68_test_vram,sizeof(result)));
        for(p=0;p<4;p++)for(x=0;x<131072;x++) {
            unsigned relative=(x-origin)&0x1ffff;
            if(p==3 || relative/128<32 || relative/128>=160 || relative%128>=(unsigned)COLS)
                assert(result[p][x]==before[p][x]);
        }
    }
    /* Large shifts leave more exposed rows than moved rows. Render each
       expected row independently to verify the row tables in both images. */
    for(int shift=-6;shift<=6;shift+=12) {
        for(y=0;y<8;y++)for(x=0;x<COLS;x++)mvwaddch(edit,y,x,'A'+y);
        wrefresh(edit);
        wscrl(edit,shift);
        wrefresh(edit);
        memcpy(result,(const void *)x68_test_vram,sizeof(result));
        for(y=0;y<8;y++) {
            int source=y+shift;
            chtype expected=source>=0 && source<8?'A'+source:' ';
            for(x=0;x<COLS;x++)mvwaddch(edit,y,x,expected);
        }
        wredrawln(edit,0,8);wrefresh(edit);
        assert(!memcmp(result,(const void *)x68_test_vram,sizeof(result)));
    }
    /* A competing full-width scroll before doupdate must safely fall back. */
    {
        WINDOW *other=newwin(2,COLS,15,0);assert(other);
        waddstr(other,"another window");wrefresh(other);
        wscrl(edit,1);wnoutrefresh(edit);
        wscrl(other,1);wnoutrefresh(other);hardware=raster_calls;doupdate();
        assert(raster_calls==hardware);delwin(other);
    }
    wscrl(edit,1000);wrefresh(edit); /* counts beyond the height are an erase */
    wscrl(edit,-1000);wrefresh(edit);
    /* Similar lines should use the small character diff, not a raster copy. */
    for(y=0;y<8;y++) {
        for(x=0;x<COLS;x++)mvwaddch(edit,y,x,'B');
        mvwaddch(edit,y,0,'0'+y);
    }
    wrefresh(edit);hardware=raster_calls;
    wscrl(edit,1);
    for(x=0;x<COLS;x++)mvwaddch(edit,7,x,x?'B':'8');
    wrefresh(edit);assert(raster_calls==hardware);
    /* An exposed row stays on the screen until it is overwritten. Scrolling
       alternating solid rows and restoring that edge needs no glyph draws. */
    for(y=0;y<8;y++)for(x=0;x<COLS;x++)mvwaddch(edit,y,x,'A'+y);
    wrefresh(edit);
    for(int direction=1;direction>=-1;direction-=2) {
        unsigned draws=x68_test_draws;
        hardware=raster_calls;
        wscrl(edit,direction);
        int edge=direction>0?7:0;
        for(x=0;x<COLS;x++)mvwaddch(edit,edge,x,direction>0?'H':'B');
        wrefresh(edit);
        assert(x68_test_draws==draws);
        if(start==0)assert(raster_calls==hardware+1);
        for(y=0;y<8;y++) {
            int serial=direction>0?(y==7?7:y+1):(y==0?1:y);
            assert(edit->row[y][0]==(chtype)('A'+serial));
        }
    }
    delwin(edit);endwin();assert(!memcmp(palette,original,sizeof(palette)));
}
int main(void)
{
    WINDOW *edit;
    int i,fg,bg,before;
    putenv("NANO_COLORS=8");
    for(i=0;i<16;i++)original[i]=palette[i]=0x1111*i;
    memset((void *)x68_test_vram,0xa5,sizeof(x68_test_vram));
    rom=(unsigned)-113;assert(!x68_text_begin(96,31));assert(!palette_writes);
    rom=0x10870318;assert(x68_text_available());assert(x68_text_begin(96,31));
    assert(stores==96*496/4);
    assert(!supervisor && x68_test_r21==0x3ff);
    /* The reserved last row and all bytes outside the editor stay untouched. */
    assert(x68_test_vram[2][(origin+496*128)&0x1ffff]==0xa5);
    assert(x68_test_vram[0][(origin+96)&0x1ffff]==0xa5);
    assert(x68_text_begin(96,31));assert(palette_writes==8);
    x68_text_frame_begin();assert(supervisor && x68_test_r21==0xff);
    unsigned writes=stores;
    x68_text_draw(2,0,'A',COLOR_WHITE,COLOR_BLACK,false);
    assert(stores-writes==32);
    writes=stores;
    x68_text_draw(2,0,'A',COLOR_MAGENTA,COLOR_BLACK,false);
    assert(stores-writes==16);
    for(fg=0;fg<8;fg++)for(bg=0;bg<8;bg++) {
        x68_text_draw(0,0,'A',fg,bg,false);check_color(fg,bg);
        static const unsigned short rgb[8]={0,0x07c0,0xf800,0xffc0,0x003e,0x07fe,0xf83e,0xfffe};
        for(int bold=0;bold<2;bold++) {
            x68_text_draw(0,0,'A',fg,bg,bold);
            x68_text_draw(2,0,'A',fg,bg,bold);
            for(int y=0;y<16;y++)for(int x=0;x<8;x++) {
                bool ink=((bold?0xc1:0x81)&(128>>x))!=0;
                assert(palette[pixel(x,y)]==rgb[ink?fg:bg]);
                assert(palette[pixel(x,y+32)]==rgb[ink?fg:bg]);
            }
            assert(x68_test_r21==0xff);
        }
    }
    assert(font_reads==1); /* cache */
    x68_text_draw(0,1,0x93fa,COLOR_RED,COLOR_BLUE,false);
    assert(palette[pixel(8,0)]==0x07c0);
    assert(palette[pixel(9,0)]==0x003e);
    assert(palette[pixel(16,0)]==0x003e);
    assert(palette[pixel(17,0)]==0x07c0);
    assert(palette[pixel(22,15)]==0x07c0);
    x68_text_draw(1,0,'A',COLOR_GREEN,COLOR_BLACK,true);
    assert(palette[pixel(1,16)]==0xf800); /* emboldening, no added palette */
    x68_test_vram[3][origin]=0x5a;
    x68_text_draw(0,0,'A',COLOR_RED,COLOR_WHITE,false);
    assert(x68_test_vram[3][origin]==0x5a); /* overlay preserved */
    x68_text_frame_end(2,3,true);assert(cursor_x==3 && cursor_y==2);
    assert(!supervisor && x68_test_r21==0x3ff);
    x68_text_end();assert(!x68_text_active());
    assert(!memcmp(palette,original,sizeof(palette)));
    before=palette_writes;x68_text_end();assert(palette_writes==before);
    backend_scroll_widths();

    /* Run curses itself through VRAM: reversal, CP932 trail changes, erasure. */
    assert(initscr());edit=newwin(2,20,0,0);assert(edit);
    init_pair(1,COLOR_RED,COLOR_GREEN);
    wattron(edit,COLOR_PAIR(1));mvwaddch(edit,0,0,'A');
    unsigned initial_draws=x68_test_draws;
    wrefresh(edit);check_color(COLOR_RED,COLOR_GREEN);
    assert(x68_test_draws==initial_draws+1);
    init_pair(0,COLOR_WHITE,COLOR_RED);doupdate();
    assert(palette[pixel(40,0)]==0x07c0);
    init_pair(0,-1,-1);doupdate();assert(pixel(40,0)==0);
    before=frames;doupdate();assert(frames==before);
    wmove(edit,1,3);wrefresh(edit);
    assert(frames==before && cursor_x==3 && cursor_y==1);
    mvwaddch(edit,0,0,'A');wrefresh(edit);assert(frames==before);
    wattron(edit,A_REVERSE);mvwaddch(edit,0,0,'A');
    wrefresh(edit);check_color(COLOR_GREEN,COLOR_RED);
    wattroff(edit,A_REVERSE|COLOR_PAIR(1));
    mvwaddstr(edit,0,0,"\x93\xfa");wrefresh(edit);before=font_reads;
    mvwaddch(edit,0,1,0xfb);wrefresh(edit);assert(font_reads==before+1);
    mvwaddstr(edit,0,0,"  ");wrefresh(edit);
    for(i=0;i<16;i++)assert(pixel(i,0)==0);
    mvwaddstr(edit,0,0,"\x83\x41");wrefresh(edit);
    mvwaddstr(edit,0,0," A");wrefresh(edit);
    assert(pixel(8,0)!=0 && pixel(9,0)==0); /* trail byte 'A' becomes ASCII */
    mvwaddstr(edit,0,0,"  ");wrefresh(edit);
    /* Refreshing an unchanged window must restore content hidden by a popup. */
    {
        WINDOW *popup=newwin(1,20,0,0);assert(popup);
        waddch(popup,'A');wrefresh(popup);assert(pixel(0,0)!=0);
        wrefresh(edit);assert(pixel(0,0)==0);delwin(popup);
    }
    delwin(edit);endwin();assert(!memcmp(palette,original,sizeof(palette)));
    scroll_checks(0);scroll_checks(0x1fe00);scroll_checks(0x1d000);
    scroll_checks(0x1fffe);scroll_checks(0x1ffff);
    /* Long clear stores must not cross into the next plane at a ring edge. */
    for(i=0;i<2;i++) {
        int p;origin=0x1fffe + i;
        memset((void *)x68_test_vram,0xa5,sizeof(x68_test_vram));
        assert(x68_text_begin(5,1));
        for(p=0;p<4;p++) {
            assert(x68_test_vram[p][origin]==0);
            assert(x68_test_vram[p][(origin+4)&0x1ffff]==0);
            assert(x68_test_vram[p][(origin+5)&0x1ffff]==0xa5);
        }
        x68_text_end();assert(!memcmp(palette,original,sizeof(palette)));
    }
    four_color_checks();
    puts("\nPASS VRAM 4/8 colors, glyphs, deferred hardware/CPU scroll, margins, overlays, wrap, restoration");
    return 0;
}
