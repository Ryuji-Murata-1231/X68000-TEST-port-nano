/* Human68k text-console curses subset for GNU nano. GPL-3.0-or-later.
 * No terminfo database or host libraries are needed on the X68000. */
#include "curses.h"
#include "cp932.h"
#include "libintl.h"
#include "text_vram.h"
#include <x68k/dos.h>
#ifdef __m68k__
#include <x68k/iocs.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>

WINDOW *stdscr;
int LINES=31, COLS=96, COLORS=8, COLOR_PAIRS=256;
static chtype *wanted_rows[64],*shown_rows[64];
/* The last window composed into each logical row, including partial windows. */
static WINDOW *row_owner[64];
static short foreground[256], background[256];
static int cursor_y, cursor_x, pushed=ERR, half_ms, saved_break=-1;
static int saved_control_modes[5];
static bool control_modes_saved;
static bool ended=true;
static bool cursor_visible=true;
static bool cursor_policy_known;
static bool pending_rows[64];
/* Rows that still differ after the queued physical scroll has completed. */
static bool scroll_changed[64];
static struct {int top,height,count;} pending_scroll;
static bool scroll_conflict;
static int displayed_y=-1,displayed_x=-1;
#ifdef X68_TEXT_TEST
unsigned x68_test_staged_rows;
unsigned x68_test_compared_rows;
#endif
static FILE *script;
static bool script_checked;
static unsigned script_pending;
static char saved_keys[712];
static bool keys_saved;
static char function_definitions[10][32];
static const char *const function_sequences[10]={
    "\033OP","\033OQ","\033OR","\033OS","\033[15~",
    "\033[17~","\033[18~","\033[19~","\033[20~","\033[21~"
};

/* Newlib's generic memcmp/memmove walk bytes on this target. Screen cells
   are aligned words: compare/move whole cells, preserving overlap order. */
static bool same_cells(const chtype *a,const chtype *b,size_t count)
{
    while(count>=4) {
        if(a[0]!=b[0] || a[1]!=b[1] || a[2]!=b[2] || a[3]!=b[3])return false;
        a+=4;b+=4;count-=4;
    }
    while(count--)if(*a++!=*b++)return false;
    return true;
}
static void copy_forward(chtype *to,const chtype *from,size_t count)
{
    while(count>=4) {
        to[0]=from[0];to[1]=from[1];to[2]=from[2];to[3]=from[3];
        to+=4;from+=4;count-=4;
    }
    while(count--)*to++=*from++;
}
/* Reuse the row buffers in the same order as a raster copy. Only sources
   outside the destination range must also retain their old contents. */
static void scroll_rows(chtype **rows,int top,int height,int n)
{
    int first=n>0?top:top-n;
    int end=n>0?top+height-n:top+height;
    int step=n>0?1:-1;
    int dest=n>0?first:end-1;
    for(int left=end-first;left>0;left--,dest+=step) {
        int src=dest+n;
        chtype *spare=rows[dest];
        rows[dest]=rows[src];
        rows[src]=spare;
        if(src<first || src>=end)copy_forward(spare,rows[dest],COLS);
    }
}

static void function_definition(char buffer[32],int index,const char *label)
{
    size_t used=0;
    memset(buffer,0,32);
    /* Human68k: FE + seven display bytes + input string + NUL.
       Keep double-width CP932 characters whole within the seven cells. */
    buffer[0]=(char)0xfe;
    memset(buffer+1,' ',7);
    while(*label && used<7) {
        unsigned c=(unsigned char)*label;
        size_t length=sjis_lead(c) && sjis_trail((unsigned char)label[1]) ? 2 : 1;
        if(used+length>7)break;
        if(c<32 || c==127)buffer[1+used]=' ';
        else memcpy(buffer+1+used,label,length);
        used+=length;label+=length;
    }
    strcpy(buffer+8,function_sequences[index]);
}

static const char *function_label(const char *tag)
{
    static const struct {const char *tag,*english,*catalog;} compact[]={
        {"Write Out","Save","Save"},
        {"Read File","Read","FKey:Read"},
        {"Justify","Reflow","FKey:Reflow"},
        {"Where Is","Search","Search"},
        {"Prev Page","PgUp","FKey:PgUp"},
        {"Next Page","PgDn","FKey:PgDn"},
        {"Cut","Cut","FKey:Cut"},
        {"Paste","Paste","FKey:Paste"}
    };
    unsigned i;
    if(!tag)return "";
    for(i=0;i<sizeof(compact)/sizeof(compact[0]);i++)if(!strcmp(tag,compact[i].tag)) {
        const char *translated=gettext(compact[i].catalog);
        return !strcmp(translated,compact[i].catalog) ? compact[i].english : translated;
    }
    return gettext(tag);
}

void x68_set_function_labels(const char *const tags[10])
{
    int i;
    if(x68_script_active())return;
    for(i=0;i<10;i++) {
        char buffer[32];
        function_definition(buffer,i,function_label(tags[i]));
        if(!memcmp(buffer,function_definitions[i],32))continue;
        memcpy(function_definitions[i],buffer,32);
        if(!ended)_dos_fnckeyst(i+1,buffer);
    }
}

static void setup_keys(void)
{
    static const struct {int number;const char *sequence;} keys[] = {
        {21,"\033[6~"},{22,"\033[5~"},{23,"\033[2~"},{24,"\033[3~"},
        {25,"\033[A"},{26,"\033[D"},{27,"\033[C"},{28,"\033[B"},
        {29,"\033[H"},{30,"\007"},{31,"\033[H"},{32,"\033u"}
    };
    unsigned i;
    if(x68_script_active())return;
    _dos_fnckeygt(0,saved_keys); keys_saved=true;
    for(i=0;i<10;i++) {
        if(!function_definitions[i][0])function_definition(function_definitions[i],i,"");
        _dos_fnckeyst(i+1,function_definitions[i]);
    }
    for(i=0;i<sizeof(keys)/sizeof(keys[0]);i++) {
        char buffer[32]={0};
        strcpy(buffer,keys[i].sequence);
        _dos_fnckeyst(keys[i].number,buffer);
    }
}

static void enter_console(void)
{
    unsigned i;
    if(!ended)return;
    saved_break=_dos_breakck(-1);
    /* Mode 0 still checks console calls, including KEYSNS. Only mode 2
       prevents Human68k from aborting before nano can read Ctrl+C. */
    _dos_breakck(_BREAKCK_KILL);
    control_modes_saved=((_dos_vernum()&0xffff)>=0x0300);
    if(control_modes_saved) {
        for(i=0;i<5;i++)saved_control_modes[i]=_dos_breakck(((i+1)<<8)|0xff);
        /* Human68k 3 also interprets ^C/^N/^P/^Q/^S independently.
           Nano needs these bytes as shortcuts, rather than console actions. */
        for(i=0;i<5;i++)_dos_breakck((i+1)<<8);
    }
    setup_keys();
    bool already_active=x68_text_active();
    bool native=x68_text_begin(COLS,LINES);
    if(shown_rows[0]) {
        /* The native clear leaves black pixels. Only use those as default
           spaces when the installed font and pair zero actually agree. */
        chtype cleared=~0UL;
        if(native && !already_active && (background[0]<0 || background[0]==COLOR_BLACK)
                && x68_text_space_is_blank())
            cleared=' ';
        for(int y=0;y<LINES;y++)
            for(int x=0;x<COLS;x++)shown_rows[y][x]=cleared;
        memset(pending_rows,1,sizeof(pending_rows));
        displayed_y=displayed_x=-1;
    }
    ended=false;
}

/* A binary key stream is useful for repeatable run68x integration tests.
 * It is opt-in; ordinary invocation always uses the DOS console. */
int x68_script_active(void)
{
    if (!script_checked) {
        const char *p=getenv("NANO_KEYFILE");
        script_checked=true;
        if (p && *p) {
            script=fopen(p,"rb");
            if (!script) { perror(p); exit(2); }
        }
    }
    return script != NULL;
}

/* A function/cursor key emits its whole ANSI sequence in one event, unlike
   separate Esc + letter presses.  Model this in NANO_KEYFILE as well. */
static unsigned script_sequence_tail(void)
{
    long position=ftell(script);
    unsigned length=0;
    int c=fgetc(script);
    if(c=='O') {
        c=fgetc(script);
        if(c>=0x40 && c<=0x7e)length=2;
    } else if(c=='[') {
        unsigned n;
        for(n=2;n<=16;n++) {
            c=fgetc(script);
            if(c>=0x40 && c<=0x7e) {length=n;break;}
            if(c<0x20 || c>0x3f)break;
        }
    }
    if(position<0 || fseek(script,position,SEEK_SET)) {
        endwin();fputs("Cannot seek NANO_KEYFILE\n",stderr);exit(3);
    }
    return length;
}

WINDOW *newwin(int h,int w,int y,int x)
{
    WINDOW *p;
    if (h<=0 || w<=0 || y<0 || x<0 || y+h>LINES || x+w>COLS) return NULL;
    p=calloc(1,sizeof(*p));
    if (!p) return NULL;
    p->cells=malloc((size_t)h*w*sizeof(chtype));
    if (!p->cells) { free(p); return NULL; }
    for(int i=0;i<h;i++)p->row[i]=p->cells+i*w;
    p->h=h; p->w=w; p->y=y; p->x=x; p->delay=-1;
    werase(p);
    return p;
}

WINDOW *initscr(void)
{
    int i;
    const char *value;
    if (stdscr) return stdscr;
    /* DOS text console uses 96 columns, 31 rows in its usual 768x512 mode.
       Overrides support 80-column and other configured text modes. */
    value=getenv("NANO_COLS"); if(value) COLS=atoi(value);
    value=getenv("NANO_LINES"); if(value) LINES=atoi(value);
    if (COLS<20 || COLS>128 || LINES<5 || LINES>64) return NULL;
    if(x68_text_available()) {
        /* A larger override must never draw over the physical F-key row. */
#ifdef __m68k__
        int maxcols,maxlines;
        maxcols=(_iocs_b_wpeek((const void *)0x970)&0xffff)+1;
        maxlines=(_iocs_b_wpeek((const void *)0x972)&0xffff)+1;
        if(COLS>maxcols)COLS=maxcols;
        if(LINES>maxlines)LINES=maxlines;
#endif
    }
    chtype *screen=malloc((size_t)LINES*COLS*sizeof(chtype));
    chtype *physical=malloc((size_t)LINES*COLS*sizeof(chtype));
    if(!screen || !physical) {free(screen);free(physical);return NULL;}
    for(i=0;i<LINES;i++) {
        wanted_rows[i]=screen+i*COLS;
        shown_rows[i]=physical+i*COLS;
        for(int x=0;x<COLS;x++)wanted_rows[i][x]=' ';
    }
    for(i=0;i<256;i++) { foreground[i]=-1; background[i]=-1; }
    stdscr=newwin(LINES,COLS,0,0);
    if(!stdscr) return NULL;
    enter_console();
    if(!x68_text_active())fputs("\033[0m\033[2J\033[H",stdout);
    return stdscr;
}
int delwin(WINDOW *w)
{
    if(!w)return ERR;
    for(int y=w->y;y<w->y+w->h;y++)
        if(row_owner[y]==w)row_owner[y]=NULL;
    free(w->cells);free(w);return OK;
}
int endwin(void)
{
    if(!ended) {
        x68_text_end();
        fputs("\033[0m",stdout); cursor_policy_known=false;curs_set(1);
        printf("\033[%d;1H\033[K",LINES); fflush(stdout);
        if(keys_saved) {_dos_fnckeyst(0,saved_keys);keys_saved=false;}
        if(control_modes_saved) {
            unsigned i;
            for(i=0;i<5;i++)if(saved_control_modes[i]>=0)
                _dos_breakck(((i+1)<<8)|saved_control_modes[i]);
            control_modes_saved=false;
        }
        if(saved_break>=0) _dos_breakck(saved_break);
        ended=true;
    }
    return OK;
}
bool isendwin(void) { return ended; }
int wmove(WINDOW *w,int y,int x)
{
    if(!w || y<0 || y>=w->h || x<0 || x>=w->w)return ERR;
    if(w->cy!=y || w->cx!=x)w->dirty=true;
    w->cy=y;w->cx=x;return OK;
}
int waddch(WINDOW *w,chtype c)
{
    if(!w)return ERR;
    w->dirty=true;
    if((c&255)=='\n') { wclrtoeol(w);w->cx=0;if(w->cy<w->h-1)w->cy++;return OK; }
    w->touched[w->cy]=true;
    w->row[w->cy][w->cx]=(c&255)|w->attr|(c&~255UL);
    if(++w->cx>=w->w) {w->cx=0;if(w->cy<w->h-1)w->cy++;}
    return OK;
}
int waddnstr(WINDOW *w,const char *s,int n)
{
    if(!w)return ERR;
    while(*s && n!=0) {
        int room=w->w-w->cx,count=0;
        chtype *target=w->row[w->cy]+w->cx;
        chtype attr=w->attr;
        if(*s=='\n') {
            waddch(w,'\n');s++;if(n>0)n--;continue;
        }
        w->dirty=true;w->touched[w->cy]=true;
        /* Compute the row address and attributes once per text run. */
        while(count<room && *s && *s!='\n' && n!=0) {
            *target++=(unsigned char)*s++|attr;
            count++;if(n>0)n--;
        }
        w->cx+=count;
        if(w->cx==w->w){w->cx=0;if(w->cy<w->h-1)w->cy++;}
    }
    return OK;
}
int waddstr(WINDOW *w,const char *s) { return waddnstr(w,s,-1); }
int wclrtoeol(WINDOW *w)
{ int x;w->dirty=true;w->touched[w->cy]=true;for(x=w->cx;x<w->w;x++)w->row[w->cy][x]=' '|w->attr;return OK; }
int werase(WINDOW *w)
{ int i;w->dirty=true;memset(w->touched,1,sizeof(w->touched));for(i=0;i<w->h*w->w;i++)w->cells[i]=' '|w->attr;w->cy=w->cx=0;return OK; }
int wattron(WINDOW *w,chtype a) {w->attr|=a;return OK;}
int wattroff(WINDOW *w,chtype a) {w->attr&=~a;return OK;}
int wnoutrefresh(WINDOW *w)
{
    int y;
    /* Shift the composition and its ownership together. An unchanged row
       from this window already contains the wanted cells after the move. */
    if(w->scroll && w->x==0 && w->w==COLS) {
        int n=w->scroll,distance=n>0?n:-n;
        WINDOW **owners=row_owner+w->y;
        int first=w->y+(n<0?distance:0);
        int end=first+w->h-distance;
        for(y=first;y<end;y++)scroll_changed[y]=pending_rows[y+n];
        memmove(owners+(n<0?distance:0),owners+(n>0?distance:0),
                (w->h-distance)*sizeof(*owners));
        scroll_rows(wanted_rows,w->y,w->h,w->scroll);
        for(y=w->y;y<w->y+w->h;y++)pending_rows[y]=true;
        if(pending_scroll.count)scroll_conflict=true;
        pending_scroll.top=w->y;pending_scroll.height=w->h;
        pending_scroll.count=w->scroll;
    }
    for(y=0;y<w->h;y++)if(w->touched[y] || row_owner[w->y+y]!=w) {
        chtype *target=wanted_rows[w->y+y]+w->x;
        const chtype *source=w->row[y];
#ifdef X68_TEXT_TEST
        x68_test_staged_rows++;
#endif
        if(!same_cells(target,source,w->w)) {
            copy_forward(target,source,w->w);
            pending_rows[w->y+y]=true;
            scroll_changed[w->y+y]=true;
        }
        w->touched[y]=false;
        row_owner[w->y+y]=w;
    }
    w->scroll=0;
    cursor_y=w->y+w->cy;cursor_x=w->x+w->cx;
    w->dirty=false;
    return OK;
}
/* Sample every fourth cell, shifting the sample column on each row.
   This only chooses a drawing strategy. Both paths still reconcile every
   changed row against the actual on-screen cells. The exposed edge is
   untouched by the raster copy and costs the same with either strategy. */
static bool scroll_worthwhile(void)
{
    int top=pending_scroll.top,height=pending_scroll.height,n=pending_scroll.count;
    int first=n<0?top-n:top, end=n>0?top+height-n:top+height;
    int margin=COLS<64?COLS:128-COLS;
    int threshold=12+(end-first)*margin/(COLS==96?4:2);
    int saved=0;
    int remaining_penalty=0,samples=(COLS+3)/4;
    for(int y=first;y<end;y++)
        if(scroll_changed[y])remaining_penalty+=samples;
    for(int y=first;y<end;y++) {
        const chtype *wanted=wanted_rows[y],*current=shown_rows[y];
        if(scroll_changed[y]) {
            const chtype *moved=shown_rows[y+n];
            remaining_penalty-=samples;
            for(int x=(y-first)&3;x<COLS;x+=4)
                saved+=(wanted[x]!=current[x])-(wanted[x]!=moved[x]);
        } else {
            /* This row is already an exact match for the moved source. */
            for(int x=(y-first)&3;x<COLS;x+=4)
                saved+=(wanted[x]!=current[x]);
        }
        /* Clean rows cannot reduce the score. Even if every remaining
           changed sample loses a cell, the final decision is now known. */
        if((saved-remaining_penalty)*4>threshold)return true;
    }
    return saved*4>threshold;
}

/* Batch the stream backend's output through one bounded buffer. The native
   VRAM backend has its own update path. */
struct ansi_buffer {
    unsigned char data[256];
    size_t used;
};

static void ansi_flush(struct ansi_buffer *out)
{
    if (out->used) {
        fwrite(out->data, 1, out->used, stdout);
        out->used = 0;
    }
}

static inline void ansi_byte(struct ansi_buffer *out, unsigned char byte)
{
    if (out->used == sizeof(out->data))
        ansi_flush(out);
    out->data[out->used++] = byte;
}

/* Human68k screen coordinates are 1..128. */
static void ansi_coordinate(struct ansi_buffer *out, unsigned short value)
{
    if (value >= 100) {
        ansi_byte(out, '1');
        value -= 100;
        ansi_byte(out, '0' + value / 10);
    } else if (value >= 10)
        ansi_byte(out, '0' + value / 10);
    ansi_byte(out, '0' + value % 10);
}

static void ansi_cursor(struct ansi_buffer *out, int y, int x)
{
    ansi_byte(out, '\033');
    ansi_byte(out, '[');
    ansi_coordinate(out, y + 1);
    ansi_byte(out, ';');
    ansi_coordinate(out, x + 1);
    ansi_byte(out, 'H');
}

int doupdate(void)
{
    int y,x;
    chtype attr=~0UL;
    enter_console();
    if(x68_text_active()) {
        bool drawing=false;
        if(pending_scroll.count && !scroll_conflict && scroll_worthwhile()) {
            int top=pending_scroll.top,height=pending_scroll.height;
            int n=pending_scroll.count,distance=n>0?n:-n;
            int destination=top+(n<0?distance:0);
            x68_text_frame_begin();drawing=true;
            if(x68_text_scroll(top,height,n)) {
                scroll_rows(shown_rows,top,height,n);
                for(y=destination;y<destination+height-distance;y++)
                    pending_rows[y]=scroll_changed[y];
            }
        }
        pending_scroll.count=0;scroll_conflict=false;
        for(y=0;y<LINES;y++)if(pending_rows[y]) {
#ifdef X68_TEXT_TEST
          x68_test_compared_rows++;
#endif
          pending_rows[y]=false;
          chtype *screen=wanted_rows[y],*physical=shown_rows[y];
          if(same_cells(screen,physical,COLS))continue;
          for(x=0;x<COLS;x++) {
            int i=x,width=1;
            unsigned code=(unsigned)(screen[i]&255);
            if(screen[i]==physical[i]) {
                if(x+1>=COLS || !sjis_lead(code) || !sjis_trail(screen[i+1]&255))continue;
                if(screen[i+1]==physical[i+1]){x++;continue;}
            }
            chtype a=screen[i]&~255UL;
            if(x+1<COLS && sjis_lead(code) && sjis_trail(screen[i+1]&255)) {
                width=2;code=(code<<8)|(screen[i+1]&255);
                if((screen[i+1]&~255UL)!=a) {
                    screen[i+1]=(screen[i+1]&255)|a;
                    row_owner[y]=NULL;
                }
            } else {
                /* A former wide glyph's trail may equal the new ASCII byte;
                   its pixels still need replacing after the lead disappears. */
                if(x+1<COLS && sjis_lead(physical[i]&255) && sjis_trail(physical[i+1]&255))
                    physical[i+1]=~0UL;
                if(code<32 || code==127 || sjis_lead(code))code=' ';
            }
            if(screen[i]!=physical[i] || (width==2 && screen[i+1]!=physical[i+1])) {
                int pair=(int)((a>>16)&255);
                int fg=foreground[pair]<0 ? COLOR_WHITE : foreground[pair];
                int bg=background[pair]<0 ? COLOR_BLACK : background[pair];
                if(a&A_REVERSE) {int temporary=fg;fg=bg;bg=temporary;}
                if(!drawing){x68_text_frame_begin();drawing=true;}
                x68_text_draw(y,x,code,fg,bg,(a&A_BOLD)!=0);
            }
            physical[i]=screen[i];
            if(width==2){physical[i+1]=screen[i+1];x++;}
          }
        }
        if(drawing)x68_text_frame_end(cursor_y,cursor_x,cursor_visible);
        else if(cursor_y!=displayed_y || cursor_x!=displayed_x)
            x68_text_cursor(cursor_y,cursor_x,cursor_visible);
        displayed_y=cursor_y;displayed_x=cursor_x;
        return OK;
    }
    struct ansi_buffer output;
    output.used = 0;
    pending_scroll.count=0;scroll_conflict=false;
    for(y=0;y<LINES;y++)if(pending_rows[y]) {
      chtype *screen=wanted_rows[y],*physical=shown_rows[y];
      pending_rows[y]=false;
      for(x=0;x<COLS;x++) {
        int i=x;
        if(x+1<COLS && sjis_lead(screen[i]&255) && sjis_trail(screen[i+1]&255)) {
            if(screen[i]!=physical[i] || screen[i+1]!=physical[i+1]) {
                /* Redraw both halves in one output run, including a changed
                   trailing byte or a color match that bisects a glyph. */
                physical[i]=~0UL;physical[i+1]=~0UL;
                if((screen[i+1]&~255UL)!=(screen[i]&~255UL)) {
                    screen[i+1]=(screen[i+1]&255)|(screen[i]&~255UL);
                    row_owner[y]=NULL;
                }
            } else {x++;continue;}
        }
        if(screen[i]==physical[i])continue;
        ansi_cursor(&output, y, x);
        while(x<COLS && screen[i]!=physical[i]) {
            chtype a=screen[i]&~255UL;
            if(a!=attr) {
                int pair=(int)((a>>16)&255);
                /* run68x forwards this stream to an ANSI host terminal.
                   Native Human68k uses the text VRAM branch above. */
                int fg=foreground[pair]<0 ? COLOR_WHITE : foreground[pair];
                int bg=background[pair]<0 ? COLOR_BLACK : background[pair];
                if(a&A_REVERSE) {int temporary=fg;fg=bg;bg=temporary;}
                ansi_byte(&output, '\033');
                ansi_byte(&output, '[');
                ansi_byte(&output, '0');
                if (a & A_BOLD) {
                    ansi_byte(&output, ';');
                    ansi_byte(&output, '1');
                }
                if (foreground[pair]>=0 || background[pair]>=0 || (a&A_REVERSE)) {
                    ansi_byte(&output, ';');
                    ansi_byte(&output, '3');
                    ansi_byte(&output, '0' + (fg & 7));
                    ansi_byte(&output, ';');
                    ansi_byte(&output, '4');
                    ansi_byte(&output, '0' + (bg & 7));
                }
                ansi_byte(&output, 'm');
                attr=a;
            }
            /* Never emit control bytes as text-console commands. */
            unsigned c=(unsigned)(screen[i]&255);
            ansi_byte(&output, c>=32 && c!=127 ? c : ' ');
            if(sjis_lead(c) && x+1<COLS && sjis_trail(screen[i+1]&255)) {
                physical[i]=screen[i];x++;i++;
                ansi_byte(&output, screen[i]&255);
            }
            physical[i]=screen[i]; x++;i++;
        }
        x--;
      }
    }
    ansi_cursor(&output, cursor_y, cursor_x);
    ansi_flush(&output);
    fflush(stdout);return OK;
}
int wrefresh(WINDOW *w)
{
    if(w==stdscr) {wredrawln(w,0,LINES);w->dirty=false;}
    else wnoutrefresh(w);
    return doupdate();
}
int wredrawln(WINDOW *w,int first,int count)
{
    int y,x;
    w->dirty=true;
    /* An explicit repaint can invalidate pixels in either the source or
       destination of a queued scroll. Reconcile that frame in full. */
    if(pending_scroll.count)scroll_conflict=true;
    for(y=first;y<w->h && y<first+count;y++) {
        pending_rows[w->y+y]=true;
        if(w!=stdscr)w->touched[y]=true;
        for(x=0;x<w->w;x++)shown_rows[w->y+y][w->x+x]=~0UL;
    }
    return OK;
}
int wscrl(WINDOW *w,int n)
{
    int first,last,i;
    if(!w)return ERR;
    if(!n)return OK;
    w->dirty=true;
    if(n>=w->h || n<=-w->h) {first=0;last=w->h;w->scroll=0;}
    else {
        int distance=n>0?n:-n;
        int source=n>0?distance:0,destination=n<0?distance:0;
        first=n>0?w->h-distance:0;last=n>0?w->h:distance;
        /* Rotate the row addresses; only the exposed rows need new cells. */
        chtype *recycled[64];
        memcpy(recycled,w->row+(n>0?0:w->h-distance),distance*sizeof(*recycled));
        memmove(w->row+destination,w->row+source,(w->h-distance)*sizeof(*recycled));
        memcpy(w->row+first,recycled,distance*sizeof(*recycled));
        if(w->x==0 && w->w==COLS)
            memmove(w->touched+destination,w->touched+source,
                    (w->h-distance)*sizeof(*w->touched));
        else
            memset(w->touched,1,w->h*sizeof(*w->touched));
        w->scroll+=n;
        if(w->scroll>=w->h || w->scroll<=-w->h)w->scroll=0;
    }
    for(i=first;i<last;i++) {
        w->touched[i]=true;
        for(int x=0;x<w->w;x++)w->row[i][x]=' '|w->attr;
    }
    return OK;
}
static int print_args(WINDOW *w,const char *fmt,va_list ap)
{ char buf[2048];vsnprintf(buf,sizeof(buf),fmt,ap);return waddstr(w,buf); }
int wprintw(WINDOW *w,const char *fmt,...)
{ int r;va_list ap;va_start(ap,fmt);r=print_args(w,fmt,ap);va_end(ap);return r; }
int mvwprintw(WINDOW *w,int y,int x,const char *fmt,...)
{ int r;va_list ap;wmove(w,y,x);va_start(ap,fmt);r=print_args(w,fmt,ap);va_end(ap);return r; }
int curs_set(int visible)
{
    bool show=visible!=0;
    if(cursor_policy_known && cursor_visible==show)return OK;
    cursor_visible=show;cursor_policy_known=true;
    displayed_y=displayed_x=-1;
    if(show)_dos_c_curon();else _dos_c_curoff();return OK;
}
int raw(void) { half_ms=0;if(stdscr)enter_console();return OK; }
int halfdelay(int n) {half_ms=n*100;return OK;}
int nodelay(WINDOW *w,bool yes) {w->delay=yes?0:-1;return OK;}
int ungetch(int c) {pushed=c;return OK;}
int napms(int ms) {if(!x68_script_active())usleep((useconds_t)ms*1000);return OK;}
int beep(void) {fputc('\a',stdout);fflush(stdout);return OK;}
int init_pair(short n,short fg,short bg)
{
    if(n<0||n>=256)return ERR;
    if(n==0 && stdscr && x68_text_active() && background[0]!=bg)
        wredrawln(stdscr,0,LINES);
    foreground[n]=fg;background[n]=bg;return OK;
}
int use_default_colors(void) {return OK;}

int wgetch(WINDOW *w)
{
    int c,elapsed=0;
    /* curses displays modified/moved windows before waiting for input.
       Nano's ordinary character edits rely on this implicit refresh. */
    if(w->dirty)wrefresh(w);
    if(pushed!=ERR){c=pushed;pushed=ERR;return c;}
    if(x68_script_active()) {
        if(w->delay==0 && !script_pending)return ERR; /* One event at each refresh. */
        c=fgetc(script);
        if(c==EOF){endwin();fputs("NANO_KEYFILE exhausted\n",stderr);exit(3);}
        if(script_pending)script_pending--;
        else if(c==27)script_pending=script_sequence_tail();
        return c;
    }
    while(!_dos_keysns()) {
        if(w->delay==0 || (half_ms && elapsed>=half_ms))return ERR;
        usleep(10000);elapsed+=10;
    }
    return _dos_inkey()&255;
}
