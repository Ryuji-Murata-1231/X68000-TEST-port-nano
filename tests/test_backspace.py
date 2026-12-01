"""Compare editing, colors, and full-refresh counts with the old deletion path."""
from pathlib import Path
import re
import shutil
import subprocess

root = Path(__file__).resolve().parents[1]
out = root / 'test-results' / 'backspace'
out.mkdir(parents=True, exist_ok=True)
shutil.copy2(root / 'tools/run68.exe', out / 'run68.exe')
flags = ['-m68000', '-O2', '-g', '-Wall', '-Wextra', '-DHAVE_CONFIG_H',
         '-I.', '-Iport', '-Ibuild/src', '-Ibuild']

def command(args):
    subprocess.run(args, cwd=root, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)

# Instrument only test copies.  Both versions share the actual production
# objects, apart from the old/new deletion condition and the refresh marker.
winio = (root / 'build/src/winio.c').read_text()
needle = 'void edit_refresh(void)\n{'
assert winio.count(needle) == 1
(out / 'winio.c').write_text(winio.replace(needle, needle+'\n\tfputs("\\036R\\036", stdout);'))
command(['m68k-xelf-gcc', *flags, '-c', str(out/'winio.c'), '-o', str(out/'winio.o')])
cut = (root / 'build/src/cut.c').read_text()
new = ('else if (united_sidescroll && openfile->brink > 0 &&\n'
       '\t\t\t\topenfile->placewewant < openfile->brink + CUSHION)')
assert cut.count(new) == 1
(out / 'oldcut.c').write_text(cut.replace(new,
    'else if (united_sidescroll && openfile->placewewant < openfile->brink + CUSHION)'))
command(['m68k-xelf-gcc', *flags, '-c', str(out/'oldcut.c'), '-o', str(out/'oldcut.o')])
objects = [str(p) for p in (root/'build').glob('*.o') if p.name not in ('cut.o', 'winio.o')]
for label, obj in [('old', out/'oldcut.o'), ('new', root/'build/cut.o')]:
    command(['m68k-xelf-gcc', '-m68000', '-o', str(out/(label+'.x')),
             *objects, str(out/'winio.o'), str(obj)])

def screen(stream):
    cells = [[(32, None, None) for _ in range(96)] for _ in range(31)]
    x = y = 0
    fg = None
    bg = None
    i = 0
    while i < len(stream):
        if stream[i:i+2] == b'\x1b[':
            m = re.match(rb'\x1b\[([0-9;?=>]*)([ -/]*)([@-~])', stream[i:])
            assert m, stream[i:i+30]
            params, _, cmd = m.groups()
            i += len(m.group())
            if params.startswith((b'?', b'>', b'=')): continue
            args = [int(p or 0) for p in params.split(b';')]
            if cmd in (b'H', b'f'):
                y = max(0, (args[0] or 1)-1)
                x = max(0, ((args[1] if len(args)>1 else 1) or 1)-1)
            elif cmd == b'm':
                for value in args:
                    if value == 0: fg = bg = None
                    elif value == 39: fg = None
                    elif value == 49: bg = None
                    elif 30 <= value <= 37: fg = value-30
                    elif 40 <= value <= 47: bg = value-40
            elif cmd == b'J' and args == [2]:
                cells = [[(32, None, None) for _ in range(96)] for _ in range(31)]
            elif cmd == b'K' and y < 31:
                for col in range(x, 96): cells[y][col] = (32, fg, bg)
            continue
        byte = stream[i]
        i += 1
        if byte == 13: x = 0
        elif byte == 10: y += 1
        elif byte >= 32:
            if y < 31 and x < 96: cells[y][x] = (byte, fg, bg)
            x += 1
    return cells

base = [b'int value_%03d = 0x12; // TODO' % n for n in range(338)]
cases = [
    ('left-backspace', b'int value = 0;', 2, b'\b', (), 1, b'nt value = 0;'),
    ('left-delete', b'int value = 0;', 1, b'\x04', (), 1, b'nt value = 0;'),
    ('eight-pairs', b'int value = 0;', 1, b'a\b'*8, (), 8, b'int value = 0;'),
    ('middle', b'int long_identifier = 0;', 15, b'\b', (), 0, None),
    ('comment-open', b'/* comment', 2, b'\b', (), 0, b'* comment'),
    ('comment-add', b'* comment', 1, b'/a\b', (), 0, b'/* comment'),
    ('comment-close', b'/* comment */ int x;', 13, b'\b', (), 0, None),
    ('preprocessor', b'#if TEST', 2, b'\b', (), 0, b'if TEST'),
    ('join-lines', b'int value = 0;', 1, b'\b', (), 0, None),
    ('horizontal', b'int value; '+b'a'*220, 100, b'\b'*8, (), 0, None),
    ('pan-left', b'int value; '+b'a'*220, 100, b'\b'*92, (), 0, None),
    ('tab', b'\tint value;', 9, b'\b', (), 1, b'int value;'),
    ('softwrap', b'int value; '+b'a'*220, 3, b'\b', ('--softwrap',), 0, None),
    ('cp932', '日本語 int value;'.encode('cp932'), 3, b'\b', (), 1,
     '本語 int value;'.encode('cp932')),
    ('undo-redo', b'int value = 0;', 2, b'\b\x1bu\x1be', (), 1, b'nt value = 0;'),
]
for index, (name, line, column, edits, args, saved_refreshes, expected_line) in enumerate(cases):
    work = out / ('t%02d' % index)
    work.mkdir(exist_ok=True)
    lines = base.copy()
    lines[149] = line
    source = b'\n'.join(lines)+b'\n'
    # Saving redraws the footer; the resulting body glyphs/colors must agree.
    outcomes = []
    for label in ('old', 'new'):
        (work/'edit.c').write_bytes(source)
        (work/'keys.bin').write_bytes(edits+b'\x0f\r\x18')
        (out/'run68.ini').write_text('[environment]\nNANO_KEYFILE=keys.bin\nHOME=.\nLANG=C\n')
        result = subprocess.run([str(out/'run68.exe'), str(out/(label+'.x')), '-I',
                                 *args, '+150,%d' % column, 'edit.c'], cwd=work,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
        assert result.returncode == 0, (name, label, result.stdout[-200:])
        (work/(label+'.bin')).write_bytes(result.stdout)
        (work/(label+'.saved')).write_bytes((work/'edit.c').read_bytes())
        marker = b'\x1eR\x1e'
        outcomes.append((screen(result.stdout.replace(marker, b'')),
                         (work/'edit.c').read_bytes(), result.stdout.count(marker)))
    assert outcomes[0][:2] == outcomes[1][:2], (name, 'screen/colors or saved bytes differ')
    if expected_line is not None:
        assert outcomes[1][1].splitlines()[149] == expected_line, name
        expected_lines = lines.copy()
        expected_lines[149] = expected_line
        expected_data = b'\n'.join(expected_lines) + b'\n'
        assert outcomes[1][1] == expected_data, (name, 'complete saved file differs')
    assert outcomes[0][2]-outcomes[1][2] == saved_refreshes, (name, [o[2] for o in outcomes])
    if name == 'pan-left':
        assert outcomes[1][2] > 1, 'Panning must still refresh the viewport'
    print('PASS %s: refresh old=%d new=%d; colors/data identical' %
          (name, outcomes[0][2], outcomes[1][2]), flush=True)
