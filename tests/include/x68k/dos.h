/* Host-side DOS model for the real console backend lifecycle test. */
#ifndef NANO_TEST_DOS_H
#define NANO_TEST_DOS_H
#define _BREAKCK_KILL 2
int _dos_breakck(int mode);
int _dos_vernum(void);
void _dos_fnckeygt(int mode,char *buffer);
void _dos_fnckeyst(int mode,const char *buffer);
int _dos_c_curon(void);
int _dos_c_curoff(void);
int _dos_keysns(void);
int _dos_inkey(void);
int _dos_super(int stack);
#endif
