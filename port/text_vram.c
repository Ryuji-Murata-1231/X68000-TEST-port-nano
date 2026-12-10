/* Text VRAM is four 1024x1024 bitplanes; no graphics screen is used.
 * Keep the console's low four color indices for its F-key/IME output.
 * GPL-3.0-or-later. */
#include "text_vram.h"
#if defined(__m68k__) || defined(X68_TEXT_TEST)
#include <x68k/iocs.h>
#include <x68k/dos.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef X68_TEXT_TEST
extern volatile unsigned char x68_test_vram[4][131072];
extern volatile unsigned short x68_test_r21;
#define VRAM(p) (x68_test_vram[p])
#define R21 x68_test_r21
unsigned x68_test_draws;
extern void x68_test_store(int plane,unsigned long offset,unsigned value,int size);
#define STORE8(p,o,v) x68_test_store(p,o,v,1)
#define STORE16(p,o,v) x68_test_store(p,o,v,2)
#define STORE32(p,o,v) x68_test_store(p,o,v,4)
#else
#define VRAM(p) ((volatile unsigned char *)(0xe00000UL+(p)*0x20000UL))
#define R21 (*(volatile unsigned short *)0xe8002aUL)
#define STORE8(p,o,v) (VRAM(p)[o]=(v))
#define STORE16(p,o,v) (*(volatile uint16_t *)(VRAM(p)+(o))=(v))
#define STORE32(p,o,v) (*(volatile uint32_t *)(VRAM(p)+(o))=(v))
#endif

static bool active;
static int columns,lines,super_stack;
static unsigned long origin;
static unsigned short saved_palette[16],access_mode;
static unsigned char *scroll_margin;
static size_t margin_size;
static int planes=3;
static unsigned plane_mask=7;
/* 0 black, 1 cyan, 2 yellow, 3 white remain compatible with CON.
 * Eight-color mode adds plane 2 for red/green/blue/magenta.
 * Four-color mode uses only planes 0/1. Plane 3 is left for overlays. */
static const unsigned char indices[8]={0,4,5,2,6,7,1,3};
/* Four-color mode retains CON's black/cyan/yellow/white palette entries. */
static const unsigned char indices4[8]={0,2,1,2,1,3,1,3};
static const unsigned short colors[8]={
    0x0000,0xf83e,0xffc0,0xfffe,0x07c0,0xf800,0x003e,0x07fe
};
struct glyph {unsigned code;unsigned char width,bits[2][32];};
static struct glyph narrow[256],wide[256];

bool x68_text_available(void)
{
    /* run68x leaves d0=-113 for its unimplemented ROMVER call. Do not
       touch its unmapped VRAM. Real ROMVER has a BCD version in bits 31:24. */
    unsigned version=(unsigned)_iocs_romver()>>24;
    return version!=0 && version!=255;
}
bool x68_text_active(void) {return active;}

void x68_text_frame_begin(void)
{
    _iocs_b_curoff();
    origin=(unsigned long)_iocs_b_lpeek((const void *)0x948)&0x1ffffUL;
    super_stack=_dos_super(0);
    access_mode=R21;
    /* Disable simultaneous-plane writes and access masking temporarily. */
    R21=access_mode&~0x300;
}
void x68_text_frame_end(int y,int x,bool cursor)
{
    R21=access_mode;
    if(super_stack>=0)_dos_super(super_stack);
    _iocs_b_locate(x,y);
    if(cursor)_iocs_b_curon();
}
void x68_text_cursor(int y,int x,bool cursor)
{
    _iocs_b_curoff();
    _iocs_b_locate(x,y);
    if(cursor)_iocs_b_curon();
}

static void clear_area(void)
{
    int p,y;
    unsigned short previous=R21;
    R21=(previous&~0x3f0)|0x1f0;
    /* One store clears all four planes at the same offset. */
    p=0;
    for(y=0;y<lines*16;y++) {
        unsigned long offset=(origin+(unsigned long)y*128)&0x1ffffUL;
        int remaining=columns;
        /* 68000 long stores need word alignment, including a ring edge. */
        if(offset&1){STORE8(p,offset,0);offset=(offset+1)&0x1ffffUL;remaining--;}
        while(remaining>=4) {
            if(offset==0x1fffeUL) {
                STORE16(p,offset,0);
                offset=0;remaining-=2;
            } else {
                STORE32(p,offset,0);
                offset=(offset+4)&0x1ffffUL;remaining-=4;
            }
        }
        while(remaining--){STORE8(p,offset,0);offset=(offset+1)&0x1ffffUL;}
    }
    R21=previous;
}

bool x68_text_begin(int cols,int rows)
{
    int i;
    if(active)return true;
    if(!x68_text_available() || cols>128 || rows>64)return false;
    columns=cols;lines=rows;
    const char *setting=getenv("NANO_COLORS");
    planes=setting && !strcmp(setting,"4") ? 2 : 3;
    plane_mask=(1U<<planes)-1;
    for(i=0;i<16;i++)saved_palette[i]=(unsigned short)_iocs_tpalet2(i,-1);
    for(i=0;i<8;i++)_iocs_tpalet2(i,colors[i]);
    active=true;
    x68_text_frame_begin();clear_area();x68_text_frame_end(0,0,false);
    return true;
}

static const struct glyph *font_for(unsigned code)
{
    struct glyph *g=code<256 ? &narrow[code] : &wide[(code^(code>>8))&255];
    struct iocs_fntbuf font;
    int row,width=code<256?1:2;
    if(g->width && g->code==code)return g;
    g->width=width;g->code=code;
    memset(&font,0,sizeof(font));_iocs_fntget(8,(int)code,&font);
    memset(g->bits,0,sizeof(g->bits));
    if(font.xl!=width*8 || font.yl!=16)return g;
    for(row=0;row<16;row++) {
        unsigned mask=font.buffer[row*width];
        if(width==2)mask=(mask<<8)|font.buffer[row*width+1];
        g->bits[0][row]=(unsigned char)(mask>>((width-1)*8));
        if(width==2)g->bits[0][16+row]=(unsigned char)mask;
        mask|=mask>>1;
        g->bits[1][row]=(unsigned char)(mask>>((width-1)*8));
        if(width==2)g->bits[1][16+row]=(unsigned char)mask;
    }
    return g;
}

bool x68_text_space_is_blank(void)
{
    const unsigned char *bits=font_for(' ')->bits[0];
    for(int y=0;y<16;y++)
        if(bits[y])return false;
    return true;
}

static void draw_column(unsigned long offset,const unsigned char *bits,
                        unsigned fore,unsigned back)
{
    int p,row;
    /* The usual black background needs glyph bits in the foreground
       planes, and zero in all remaining planes. Avoid per-plane dispatch. */
    if(back==0 && offset<=0x1ffffUL-15*128) {
        unsigned short previous=R21;
        unsigned short base=(previous&~0x3f0)|0x100;
        if(fore!=plane_mask) {
            R21=base|((fore^plane_mask)<<4);
#pragma GCC unroll 16
            for(row=0;row<16;row++)STORE8(0,offset+row*128,0);
        }
        if(fore) {
            R21=base|(fore<<4);
#pragma GCC unroll 16
            for(row=0;row<16;row++)STORE8(0,offset+row*128,bits[row]);
        }
        R21=previous;
        return;
    }
    for(p=0;p<planes;p++) {
        const unsigned char *source=bits;
        unsigned char mask=(fore^back)&(1<<p) ? 255 : 0;
        unsigned char fill=back&(1<<p) ? 255 : 0;
        if(offset<=0x1ffffUL-15*128) {
            if(mask) {
#pragma GCC unroll 16
                for(row=0;row<16;row++)STORE8(p,offset+row*128,source[row]^fill);
            } else {
#pragma GCC unroll 16
                for(row=0;row<16;row++)STORE8(p,offset+row*128,fill);
            }
        } else {
            unsigned long position=offset;
            for(row=0;row<16;row++) {
                STORE8(p,position,(*source&mask)^fill);
                source++;position=(position+128)&0x1ffffUL;
            }
        }
    }
}

void x68_text_draw(int y,int x,unsigned code,int fg,int bg,bool bold)
{
#ifdef X68_TEXT_TEST
    x68_test_draws++;
#endif
    const struct glyph *font=font_for(code);
    unsigned long offset=(origin+(unsigned long)y*2048+x)&0x1ffffUL;
    const unsigned char *mapping=planes==2?indices4:indices;
    unsigned fore=mapping[fg&7],back=mapping[bg&7];
    /* Preserve text contrast when two distinct requested colors collapse. */
    if(planes==2 && (fg&7)!=(bg&7) && fore==back)fore=back==3?0:3;
    const unsigned char *bits=font->bits[bold?1:0];
    draw_column(offset,bits,fore,back);
    if(font->width==2 && x+1<columns)
        draw_column((offset+1)&0x1ffffUL,bits+16,fore,back);
}

/* In the standard 96-column mode each right margin is eight aligned
   longwords. Walk both strips by pointer; a variable-size Newlib memcpy
   per scanline is particularly expensive on the 68000. */
static void copy_margin(unsigned char *to,int to_stride,const unsigned char *from,
                        int from_stride,int width,int scanlines)
{
    if(width==32) {
        for(int y=0;y<scanlines;y++) {
            unsigned char *dest=__builtin_assume_aligned(to+y*to_stride,2);
            const unsigned char *src=__builtin_assume_aligned(from+y*from_stride,2);
#pragma GCC unroll 8
            for(int x=0;x<32;x+=4)
                __builtin_memcpy(dest+x,src+x,4);
        }
    } else {
        for(int y=0;y<scanlines;y++)
            memcpy(to+y*to_stride,from+y*from_stride,width);
    }
}

bool x68_text_scroll(int top,int height,int count)
{
    int distance,rows,source,destination,p,y,x;
    unsigned long src,dst;
    if(!active || top<0 || height<=0 || top+height>lines ||
       count<=-height || count>=height || !count)return false;
    distance=count>0?count:-count;
    rows=height-distance;
    source=top+(count>0?distance:0);
    destination=top+(count<0?distance:0);
    src=(origin+(unsigned long)source*2048)&0x1ffffUL;
    dst=(origin+(unsigned long)destination*2048)&0x1ffffUL;
    /* A raster block is four complete 1024-dot scanlines. Keep the hidden
       right margin intact, and leave plane 3 (IME/overlays) untouched. */
    if(columns>=64 && !(origin&511) && src+(unsigned long)rows*2048<=0x20000UL &&
       dst+(unsigned long)rows*2048<=0x20000UL) {
        int tail=128-columns,scanlines=rows*16;
        /* Most of the old right margin survives in the shifted destination.
           Only the edge displaced out of it needs temporary storage. */
        int edge_lines=(distance<rows?distance:rows)*16;
        int retained_lines=scanlines-edge_lines;
        int edge_start=count>0?0:retained_lines;
        size_t plane_bytes=(size_t)edge_lines*tail;
        size_t bytes=planes*plane_bytes;
        unsigned char *saved=scroll_margin;
        if(bytes>margin_size) {
            saved=realloc(scroll_margin,bytes);
            if(saved){scroll_margin=saved;margin_size=bytes;}
        }
        if(!bytes || saved) {
            unsigned short previous=R21;
            int blocks=rows*4,from=(int)(src>>9),to=(int)(dst>>9);
            if(tail)for(p=0;p<planes;p++)
                copy_margin(saved+p*plane_bytes,tail,
                            (const unsigned char *)VRAM(p)+dst+columns+edge_start*128,
                            128,tail,edge_lines);
            if(count<0){from+=blocks-1;to+=blocks-1;}
            _iocs_txrascpy((from<<8)|to,blocks,(count<0?0xff00:0)|plane_mask);
            R21=previous;
            if(tail)for(p=0;p<planes;p++) {
                unsigned char *margin=(unsigned char *)VRAM(p)+dst+columns;
                /* Undo the shift within the contiguous destination in
                   memmove order, then put the saved edge back. */
                if(retained_lines>0) {
                    if(count>0)
                        copy_margin(margin+(scanlines-1)*128,-128,
                                    margin+(retained_lines-1)*128,-128,tail,retained_lines);
                    else
                        copy_margin(margin,128,margin+edge_lines*128,128,tail,retained_lines);
                }
                copy_margin(margin+edge_start*128,128,saved+p*plane_bytes,tail,
                            tail,edge_lines);
            }
            return true;
        }
    }
    /* Non-aligned/wrapped origins and allocation failure use a bounded CPU
       copy. Direction follows memmove, including overlap in the VRAM ring. */
    for(p=0;p<planes;p++)for(y=0;y<rows*16;y++) {
        int row=count>0?y:rows*16-1-y;
        unsigned long a=(src+(unsigned long)row*128)&0x1ffffUL;
        unsigned long b=(dst+(unsigned long)row*128)&0x1ffffUL;
        x=0;
        if((a|b)&1) {
            for(;x<columns;x++)VRAM(p)[(b+x)&0x1ffffUL]=VRAM(p)[(a+x)&0x1ffffUL];
        } else {
            for(;x+4<=columns && a+x<=0x1fffcUL && b+x<=0x1fffcUL;x+=4)
                *(volatile uint32_t *)(VRAM(p)+b+x)=*(volatile uint32_t *)(VRAM(p)+a+x);
            for(;x<columns;x++)VRAM(p)[(b+x)&0x1ffffUL]=VRAM(p)[(a+x)&0x1ffffUL];
        }
    }
    return true;
}
void x68_text_end(void)
{
    int i;
    if(!active)return;
    x68_text_frame_begin();clear_area();x68_text_frame_end(lines-1,0,false);
    for(i=0;i<16;i++)_iocs_tpalet2(i,saved_palette[i]);
    free(scroll_margin);scroll_margin=NULL;margin_size=0;
    active=false;
}
#else
/* Windows-host unit tests use the stream backend unless X68_TEXT_TEST. */
bool x68_text_available(void) {return false;}
bool x68_text_begin(int columns,int lines) {(void)columns;(void)lines;return false;}
bool x68_text_active(void) {return false;}
bool x68_text_space_is_blank(void) {return false;}
void x68_text_frame_begin(void) {}
void x68_text_draw(int y,int x,unsigned c,int f,int b,bool bold)
{(void)y;(void)x;(void)c;(void)f;(void)b;(void)bold;}
bool x68_text_scroll(int top,int height,int count)
{(void)top;(void)height;(void)count;return false;}
void x68_text_frame_end(int y,int x,bool cursor) {(void)y;(void)x;(void)cursor;}
void x68_text_cursor(int y,int x,bool cursor) {(void)y;(void)x;(void)cursor;}
void x68_text_end(void) {}
#endif
