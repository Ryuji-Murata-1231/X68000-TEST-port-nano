"""Build Windows run68x with DOS WRITE(0), console, and CMPA flag fixes."""
from pathlib import Path
import shutil
import subprocess
import sys

source=Path(sys.argv[1])
out=Path('build/run68x')
shutil.copytree(source,out,dirs_exist_ok=True)
p=out/'src/doscall.c'
s=p.read_text(encoding='utf-8')
old='  if (len == 0) return 0;'
assert old in s
s=s.replace(old, '''  if (len == 0) {
#ifdef _WIN32
    HANDLE handle=finfo[hdl].host.handle;
    if (GetFileType(handle)==FILE_TYPE_DISK)
      return SetEndOfFile(handle) ? 0 : -19;
#endif
    return 0;
  }''')
# Upstream peeks a single INPUT_RECORD but reads three, losing buffered keys
# and all non-ASCII special keys. Keep a CP932/ANSI byte queue for _INPOUT.
start=s.index('        FILEINFO* finfop = &finfo[0];',s.index('case 0x06:'))
stop=s.index('#else',start)
s=s[:start]+'''        rd[0] = NanoConsoleInput(srt == 0xff);
'''+s[stop:]
start=s.index('      c = _getch();',s.index('case 0x07: /* INKEY */'))
stop=s.index('      rd[0] = c;',start)
s=s[:start]+'''#ifdef _WIN32
      while (!(c = NanoConsoleInput(true))) Sleep(1);
#else
      c = _getch();
#endif
'''+s[stop:]
old='''      if (_kbhit() != 0)
        rd[0] = -1;
      else
        rd[0] = 0;'''
assert old in s
s=s.replace(old,'''#ifdef _WIN32
      rd[0] = NanoConsoleInput(false) ? -1 : 0;
#else
'''+old+'''\n#endif''',1)
helper=r'''
#ifdef _WIN32
static HANDLE nano_input_handle;
static DWORD nano_original_mode;
static bool nano_mode_saved;
static void NanoRestoreConsole(void) {
  if(nano_mode_saved) SetConsoleMode(nano_input_handle,nano_original_mode);
}
static int NanoConsoleInput(bool consume) {
  static unsigned char queue[64];
  static unsigned pos,length;
  HANDLE handle=finfo[0].host.handle;
  INPUT_RECORD record;
  DWORD count=0,mode;
  if(!nano_mode_saved && GetConsoleMode(handle,&mode)) {
    nano_input_handle=handle;nano_original_mode=mode;nano_mode_saved=true;
    SetConsoleMode(handle,mode&~(ENABLE_LINE_INPUT|ENABLE_ECHO_INPUT|ENABLE_PROCESSED_INPUT));
    atexit(NanoRestoreConsole);
  }
  while(pos==length) {
    const char *sequence=NULL;
    WCHAR wc;
    KEY_EVENT_RECORD *key;
    if(!PeekConsoleInputW(handle,&record,1,&count)||!count)return 0;
    if(!ReadConsoleInputW(handle,&record,1,&count)||!count)return 0;
    if(record.EventType!=KEY_EVENT || !record.Event.KeyEvent.bKeyDown)continue;
    key=&record.Event.KeyEvent; wc=key->uChar.UnicodeChar;
    switch(key->wVirtualKeyCode) {
      case VK_UP:sequence="\033[A";break;
      case VK_DOWN:sequence="\033[B";break;
      case VK_RIGHT:sequence="\033[C";break;
      case VK_LEFT:sequence="\033[D";break;
      case VK_HOME:sequence="\033[H";break;
      case VK_END:sequence="\033[F";break;
      case VK_INSERT:sequence="\033[2~";break;
      case VK_DELETE:sequence="\033[3~";break;
      case VK_PRIOR:sequence="\033[5~";break;
      case VK_NEXT:sequence="\033[6~";break;
      case VK_F1:sequence="\033OP";break;
      case VK_F2:sequence="\033OQ";break;
      case VK_F3:sequence="\033OR";break;
      case VK_F4:sequence="\033OS";break;
      case VK_F5:sequence="\033[15~";break;
      case VK_F6:sequence="\033[17~";break;
      case VK_F7:sequence="\033[18~";break;
      case VK_F8:sequence="\033[19~";break;
      case VK_F9:sequence="\033[20~";break;
      case VK_F10:sequence="\033[21~";break;
      case VK_TAB:if(key->dwControlKeyState&SHIFT_PRESSED)sequence="\033[Z";break;
    }
    pos=length=0;
    if(sequence) {
      length=(unsigned)strlen(sequence);memcpy(queue,sequence,length);
    } else if(wc) {
      if(key->dwControlKeyState&(LEFT_ALT_PRESSED|RIGHT_ALT_PRESSED))queue[length++]=27;
      length+=WideCharToMultiByte(932,0,&wc,1,(char*)queue+length,8,NULL,NULL);
    }
  }
  return queue[consume?pos++:pos];
}
#endif
'''
marker='static Long Gets(Long);'
assert marker in s
s=s.replace(marker,helper+'\n'+marker)
p.write_text(s,encoding='utf-8')
# CMPA.W sign-extends its source and compares all 32 address bits.
# A word-sized CCR update mistakes addresses such as 0x000d0000 for NULL.
p=out/'src/line_b.c'
s=p.read_text(encoding='utf-8')
old='cmp_conditions(src_data, old, ans, size);'
assert s.count(old)==1
p.write_text(s.replace(old,'cmp_conditions(src_data, old, ans, S_LONG);'),encoding='utf-8')
Path('tools').mkdir(exist_ok=True)
sources=sorted((out/'src').glob('*.c'))
cmd=['gcc','-std=gnu11','-O2','-funsigned-char','-fexec-charset=cp932',
     '-Wno-incompatible-pointer-types',*[str(p) for p in sources],
     '-o','tools/run68.exe','-static','-lshlwapi','-lm']
subprocess.run(cmd,check=True)
shutil.copy2(source/'LICENCE','tools/run68-LICENCE')
print('Built tools/run68.exe (isolated run68x with DOS/console/CMPA fixes)')
