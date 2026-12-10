/* XM6/real-hardware checks; intentionally not run under run68x.
 * Build: m68k-xelf-gcc -m68000 -O2 -g -Wall -Wextra -Iport
 *        tests/native_vram.c port/text_vram.c -o test-results/tvcheck.x */
#include "text_vram.h"
#include <x68k/iocs.h>
#include <x68k/dos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct snapshot {unsigned short palette[16],r21;int modes[6];char keys[712];};
static void snapshot(struct snapshot *s)
{
    int i;memset(s,0,sizeof(*s));
    for(i=0;i<16;i++)s->palette[i]=(unsigned short)_iocs_tpalet2(i,-1);
    s->r21=(unsigned short)_iocs_b_wpeek((void *)0xe8002a);
    s->modes[0]=_dos_breakck(-1);
    for(i=1;i<6;i++)s->modes[i]=_dos_breakck((i<<8)|255);
    _dos_fnckeygt(0,s->keys);
}
static unsigned pixel(unsigned long origin,int x,int y)
{
    unsigned result=0;int p;
    unsigned long offset=(origin+y*128+x/8)&0x1ffff;
    for(p=0;p<4;p++)if(*(volatile unsigned char *)(0xe00000UL+p*0x20000UL+offset)&(128>>(x&7)))result|=1<<p;
    return result;
}
int main(int argc,char **argv)
{
    struct snapshot before,after;
    FILE *file;
    int i,errors=0;
    if(argc!=2)return 2;
    if(!strcmp(argv[1],"before")) {
        snapshot(&before);file=fopen("A:/TVSTATE.BIN","wb");
        if(!file)return 2;
        i=fwrite(&before,1,sizeof(before),file);fclose(file);
        return i==sizeof(before)?0:2;
    }
    if(!strcmp(argv[1],"after")) {
        snapshot(&after);file=fopen("A:/TVSTATE.BIN","rb");
        if(!file)return 2;
        i=fread(&before,1,sizeof(before),file);fclose(file);
        if(i!=sizeof(before))return 2;
        printf("Palette: %s\n",memcmp(before.palette,after.palette,sizeof(before.palette))?"FAIL":"PASS");
        printf("CRTC access mode: %s\n",before.r21==after.r21?"PASS":"FAIL");
        printf("BREAKCK modes: %s\n",memcmp(before.modes,after.modes,sizeof(before.modes))?"FAIL":"PASS");
        printf("All function-key definitions: %s\n",memcmp(before.keys,after.keys,sizeof(before.keys))?"FAIL":"PASS");
        return memcmp(&before,&after,sizeof(before))?1:0;
    }
    if(!strcmp(argv[1],"self")) {
        static const unsigned short rgb[8]={0,0x07c0,0xf800,0xffc0,0x003e,0x07fe,0xf83e,0xfffe};
        unsigned short actual[16];
        struct iocs_fntbuf font;
        int fg,bg,x,y,width,k;
        unsigned long origin;
        unsigned codes[]={ 'A',0xa6,0x93fa,0x967b };
        file=fopen("A:/TVSELF.LOG","w");if(!file)return 2;
        snapshot(&before);
        fprintf(file,"ROMVER=%08x, origin=%08x, geometry=%dx%d\n",_iocs_romver(),_iocs_b_lpeek((void *)0x948),
            (_iocs_b_wpeek((void *)0x970)&65535)+1,(_iocs_b_wpeek((void *)0x972)&65535)+1);
        if(!x68_text_begin(96,31)){fputs("FAIL native backend\n",file);fclose(file);return 1;}
        for(i=0;i<16;i++)actual[i]=(unsigned short)_iocs_tpalet2(i,-1);
        origin=(unsigned long)_iocs_b_lpeek((void *)0x948)&0x1ffff;
        for(k=0;k<4;k++) {
            memset(&font,0,sizeof(font));_iocs_fntget(8,codes[k],&font);
            width=codes[k]<256?1:2;
            fprintf(file,"font %04x: %dx%d\n",codes[k],font.xl,font.yl);
            if(font.xl!=width*8 || font.yl!=16){errors++;continue;}
            x68_text_frame_begin();
            for(fg=0;fg<8;fg++)for(bg=0;bg<8;bg++) {
                x68_text_draw(0,1,codes[k],fg,bg,false);
                for(y=0;y<16;y++)for(x=0;x<width*8;x++) {
                    int set=(font.buffer[y*width+x/8]&(128>>(x&7)))!=0;
                    int fore=fg,back=bg;
                    const char *mode=getenv("NANO_COLORS");
                    if(mode && !strcmp(mode,"4")) {
                        static const int mapped[8]={0,3,6,3,6,7,6,7};
                        fore=mapped[fg];back=mapped[bg];
                        if(fg!=bg && fore==back)fore=back==7?0:7;
                    }
                    if(actual[pixel(origin,8+x,y)]!=rgb[set?fore:back])errors++;
                }
            }
            x68_text_frame_end(0,0,false);
        }
        x68_text_end();snapshot(&after);
        if(memcmp(&before,&after,sizeof(before)))errors++;
        fprintf(file,"%s native VRAM: 4 glyphs x 64 color pairs; palette/CRTC/key restoration; errors=%d\n",errors?"FAIL":"PASS",errors);
        fclose(file);return errors?1:0;
    }
    return 2;
}
