"""Compare actual scroll/edit display streams with a saved Human68k nano.x."""
from pathlib import Path
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
reference = Path(sys.argv[1]).resolve()
out = root / 'test-results' / 'sframes'
out.mkdir(parents=True, exist_ok=True)
shutil.copy2(root / 'tools/run68.exe', out / 'run68.exe')

program = ''.join(f'\tint v{i} = {i}; /* 日本語{" 折り返し" * (i % 7)} */\n'
                  for i in range(80)).encode('cp932')
long_line = b'\t/* ' + '日本語 abc\t'.encode('cp932') * 48 + b' */\n'
wrapped = b'int first;\n' + long_line + b'char middle;\n' + long_line + b'int last;\n'
down, up = b'\x1b[B', b'\x1b[A'
page_down, page_up = b'\x1b[6~', b'\x1b[5~'
scroll_down, scroll_up = b'\x1b=', b'\x1b-'
cases = [
    ('arrows', program, [], down * 36 + up * 29),
    ('both-directions', program, ['-l'], scroll_down * 23 + scroll_up * 17),
    ('wrap-pages', program, ['-Sl'], page_down * 4 + up * 9 + page_up * 2),
    ('selection', program, ['-Sl'], b'\x1ba' + down * 31 + up * 20 + b'\x1ba'),
    ('help-return', program, ['-Sl'], down * 25 + b'\x07' + page_down + b'\x18' + up * 14),
    ('inside-long-line', wrapped, ['-Sl'], scroll_down * 12 + scroll_up * 7 + page_down),
    ('last-chunk', wrapped, ['-Sl'], b'\x1b/' + scroll_down * 7 + scroll_up * 5 + b'\x1b\\'),
    ('marked-wrap-at-blanks', wrapped, ['-Sl', '--atblanks'],
     b'\x1ba' + down * 16 + scroll_up * 4 + up * 7 + b'\x1ba'),
    ('short-file', b'\tint x;\n\nchar y;\n', ['-Sl'], scroll_down * 4 + scroll_up * 3 + b'\x1b\\'),
]
(out / 'run68.ini').write_text('[environment]\nNANO_KEYFILE=keys.bin\n'
                               'LANG=ja_JP\nNANO_COLS=40\nNANO_LINES=12\n')
for index, (name, source, options, motion) in enumerate(cases):
    work = out / ('t%d' % index)
    work.mkdir(exist_ok=True)
    target = work / 'sample.c'
    def session(keys):
        (work / 'keys.bin').write_bytes(keys)
        return subprocess.run([out / 'run68.exe', 'edit.x', '-I', *options, 'sample.c'],
                              cwd=work, capture_output=True, timeout=45, check=True).stdout

    # Compare the whole navigation stream, including return from help.
    frames = []
    for editor in (reference, root / 'nano.x'):
        shutil.copyfile(editor, work / 'edit.x')
        target.write_bytes(source)
        frames.append(session(motion + b'\x18'))
    assert frames[0] == frames[1], name
    # The input fixture is the independent oracle for the candidate's save.
    session(motion + b'!\x0f\r\x18')
    saved = target.read_bytes()
    assert saved.count(b'!') == 1 and saved.replace(b'!', b'') == source, name
    print('PASS navigation stream and complete edited file:', name, flush=True)
