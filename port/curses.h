/* Small curses subset for GNU nano on Human68k. GPL-3.0-or-later. */
#ifndef X68_CURSES_H
#define X68_CURSES_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#define TRUE 1
#define FALSE 0
#define ERR (-1)
#define OK 0
typedef unsigned long chtype;
typedef chtype attr_t;
typedef struct {
    int h,w,y,x,cy,cx,delay,scroll;
    chtype attr,*cells,*row[64];
    bool dirty,touched[64];
    unsigned long generation;
} WINDOW;
extern WINDOW *stdscr;
#define curscr stdscr
extern int LINES, COLS, COLORS, COLOR_PAIRS;
#define A_NORMAL 0UL
#define A_REVERSE 0x100UL
#define A_BOLD 0x200UL
#define A_ITALIC 0x400UL
#define COLOR_PAIR(n) ((chtype)(n)<<16)
#define COLOR_BLACK 0
#define COLOR_RED 1
#define COLOR_GREEN 2
#define COLOR_YELLOW 3
#define COLOR_BLUE 4
#define COLOR_MAGENTA 5
#define COLOR_CYAN 6
#define COLOR_WHITE 7
#define KEY_DOWN 0402
#define KEY_UP 0403
#define KEY_LEFT 0404
#define KEY_RIGHT 0405
#define KEY_HOME 0406
#define KEY_BACKSPACE 0407
#define KEY_F0 0410
#define KEY_F(n) (KEY_F0+(n))
#define KEY_DC 0512
#define KEY_IC 0513
#define KEY_EOL 0517
#define KEY_SF 0520
#define KEY_SR 0521
#define KEY_NPAGE 0522
#define KEY_PPAGE 0523
#define KEY_ENTER 0527
#define KEY_A1 0534
#define KEY_A3 0535
#define KEY_B2 0536
#define KEY_C1 0537
#define KEY_C3 0540
#define KEY_BTAB 0541
#define KEY_BEG 0542
#define KEY_CANCEL 0543
#define KEY_END 0550
#define KEY_SBEG 0572
#define KEY_SCANCEL 0573
#define KEY_SDC 0577
#define KEY_SEND 0602
#define KEY_SHOME 0607
#define KEY_SIC 0610
#define KEY_SLEFT 0611
#define KEY_SNEXT 0614
#define KEY_SPREVIOUS 0616
#define KEY_SRIGHT 0622
#define KEY_SUSPEND 0627
#define KEY_SSUSPEND 0625
#define KEY_MOUSE 0631
#define KEY_RESIZE 0632
#define KEY_MAX 0777
WINDOW *initscr(void);
WINDOW *newwin(int h,int w,int y,int x);
int delwin(WINDOW *w);
int endwin(void);
bool isendwin(void);
int wmove(WINDOW *w,int y,int x);
int waddch(WINDOW *w,chtype c);
int waddnstr(WINDOW *w,const char *s,int n);
int waddstr(WINDOW *w,const char *s);
int wclrtoeol(WINDOW *w);
int werase(WINDOW *w);
int wnoutrefresh(WINDOW *w);
int wrefresh(WINDOW *w);
int doupdate(void);
int wredrawln(WINDOW *w,int first,int count);
int wscrl(WINDOW *w,int n);
int wattron(WINDOW *w,chtype a);
int wattroff(WINDOW *w,chtype a);
int wprintw(WINDOW *w,const char *fmt,...);
int mvwprintw(WINDOW *w,int y,int x,const char *fmt,...);
int wgetch(WINDOW *w);
int ungetch(int c);
int nodelay(WINDOW *w,bool yes);
int curs_set(int visible);
int raw(void);
int halfdelay(int tenths);
int napms(int ms);
int beep(void);
int init_pair(short n,short fg,short bg);
int use_default_colors(void);
int x68_script_active(void);
void x68_set_function_labels(const char *const tags[10]);
#define mvwaddch(w,y,x,c) (wmove(w,y,x),waddch(w,c))
#define mvwaddstr(w,y,x,s) (wmove(w,y,x),waddstr(w,s))
#define mvwaddnstr(w,y,x,s,n) (wmove(w,y,x),waddnstr(w,s,n))
#define refresh() wrefresh(stdscr)
#define clear() (werase(stdscr),wredrawln(stdscr,0,LINES))
#define erase() werase(stdscr)
#define getmaxyx(w,y,x) ((y)=(w)->h,(x)=(w)->w)
#define getyx(w,y,x) ((y)=(w)->cy,(x)=(w)->cx)
static inline int x68_noop(void) {return OK;}
#define keypad(w,b) ((void)(w),(void)(b),x68_noop())
#define scrollok(w,b) ((void)(w),(void)(b),x68_noop())
#define noecho() x68_noop()
#define nonl() x68_noop()
#define typeahead(n) ((void)(n),x68_noop())
#define has_colors() TRUE
#define start_color() x68_noop()
#endif
