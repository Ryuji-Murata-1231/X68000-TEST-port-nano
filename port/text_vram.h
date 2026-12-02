/* X68000 text-plane renderer. GPL-3.0-or-later. */
#ifndef NANO_TEXT_VRAM_H
#define NANO_TEXT_VRAM_H
#include <stdbool.h>
bool x68_text_available(void);
bool x68_text_begin(int columns,int lines);
bool x68_text_active(void);
bool x68_text_space_is_blank(void);
void x68_text_frame_begin(void);
void x68_text_draw(int y,int x,unsigned code,int fg,int bg,bool bold);
/* Move existing full-width rows inside a frame; exposed rows are unchanged. */
bool x68_text_scroll(int top,int height,int count);
void x68_text_frame_end(int y,int x,bool cursor);
void x68_text_cursor(int y,int x,bool cursor);
void x68_text_end(void);
#endif
