"""Check the real editor's displayed glyphs AND all eight logical ANSI colors."""
import os
import argparse
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'test-results' / 'syntax'
OUT.mkdir(parents=True, exist_ok=True)
EMULATOR = OUT / 'run68.exe'
EDITOR = ROOT / 'nano.x'
shutil.copy2(ROOT / 'tools/run68.exe', EMULATOR)
SOURCE = b'''#include <stdio.h>
#define LIMIT 0x2A
int main(void) {
    int printable = 7;
    if (LIMIT) return 0;
    const char *s = "if int return";
    // int comment
    /* for comment
       return comment
    */
    return 0;
}
'''


def screen(output):
    """Decode cursor movement/SGR so interface colors cannot satisfy tests."""
    cells = [[(32, None) for _ in range(96)] for _ in range(31)]
    y = x = 0
    fg = None
    index = 0
    while index < len(output):
        if output[index:index + 2] == b'\x1b[':
            match = re.match(rb'\x1b\[([0-9;?=>]*)([ -/]*)([@-~])', output[index:])
            if not match:
                raise AssertionError(output[index:index + 30])
            params, _, command = match.groups()
            index += len(match.group())
            if params.startswith((b'?', b'>', b'=')):
                continue
            args = [int(part or 0) for part in params.split(b';')]
            if command in (b'H', b'f'):
                y = max(0, (args[0] or 1) - 1)
                x = max(0, ((args[1] if len(args) > 1 else 1) or 1) - 1)
            elif command == b'm':
                for value in args:
                    if value in (0, 39):
                        fg = None
                    elif 30 <= value <= 37:
                        fg = value - 30
            elif command == b'J' and args == [2]:
                cells = [[(32, None) for _ in range(96)] for _ in range(31)]
            elif command == b'K' and y < 31:
                for column in range(x, 96):
                    cells[y][column] = (32, fg)
            continue
        byte = output[index]
        index += 1
        if byte == 13:
            x = 0
        elif byte == 10:
            y += 1
        elif byte >= 32:
            if y < 31 and x < 96:
                cells[y][x] = (byte, fg)
            x += 1
    return cells


def run(name, filename='sample.c', args=(), keys=b'\x18', rc=None, extra=None,
        language='C', no_color=False, following=()):
    work = OUT / name
    work.mkdir(exist_ok=True)
    (work / filename).write_bytes(SOURCE)
    (work / 'keys.bin').write_bytes(keys)
    if rc is not None:
        (work / 'nanorc').write_bytes(rc)
    for path, data in (extra or {}).items():
        (work / path).write_bytes(data)
    environment = '[environment]\nNANO_KEYFILE=keys.bin\nHOME=.\nLANG=' + language + '\n'
    if no_color:
        environment += 'NO_COLOR=1\n'
    (OUT / 'run68.ini').write_text(environment)
    result = subprocess.run([str(EMULATOR), str(EDITOR), *args, filename, *following],
                            cwd=work, env=dict(os.environ, NANO_KEYFILE='keys.bin'),
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=20)
    (work / 'console.bin').write_bytes(result.stdout)
    assert result.returncode == 0, (name, result.returncode, result.stdout[-500:])
    assert b'Bad regex' not in result.stdout and b'Error in' not in result.stdout, name
    assert (work / filename).read_bytes() == SOURCE, name
    return screen(result.stdout)


def token(cells, line, word, color):
    text = SOURCE.splitlines()[line - 1]
    start = text.index(word)
    actual = cells[line][start:start + len(word)]
    assert bytes(byte for byte, _ in actual) == word, (line, word, actual)
    # The run68x stream backend emits the same logical ANSI colors as VRAM.
    assert all(fg == color for _, fg in actual), (line, word, color, actual)


def check_c(cells):
    token(cells, 1, b'#include', 6)
    token(cells, 2, b'0x2A', 5)
    token(cells, 3, b'int', 2)
    token(cells, 3, b'void', 2)
    token(cells, 4, b'printable', None)  # Contains "int", but isn't a keyword.
    token(cells, 5, b'if', 3)
    token(cells, 5, b'return', 5)
    token(cells, 6, b'"if int return"', 3)
    token(cells, 7, b'int comment', 4)
    token(cells, 8, b'for comment', 4)
    token(cells, 9, b'return comment', 4)
    token(cells, 11, b'return', 5)  # Comment color must end at */.


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--editor', type=Path, default=EDITOR)
    EDITOR = parser.parse_args().editor.resolve()
    for filename in ('sample.c', 'SAMPLE.C', 'sample.h', 'SAMPLE.H', 'sample.cpp', 'SAMPLE.CPP',
                     'sample.cc', 'sample.cxx'):
        check_c(run('extension-' + filename, filename=filename))
        print('PASS syntax extension ' + filename)
    check_c(run('ignore-rcfiles', args=('-I',)))
    print('PASS syntax with -I and no external configuration')
    check_c(run('japanese-ui', language='ja_JP'))
    print('PASS syntax with Japanese UI')
    check_c(run('no-color', no_color=True))
    print('PASS NO_COLOR retains source highlighting')
    check_c(run('forced-c', filename='sample.txt', args=('-I', '-Y', 'c')))
    print('PASS explicit -Y c')
    for name, filename, args in (('plain-text', 'sample.txt', ('-I',)),
                                 ('disabled', 'sample.c', ('-I', '-Y', 'none'))):
        cells = run(name, filename=filename, args=args)
        token(cells, 3, b'int', None)
        token(cells, 5, b'return', None)
        print('PASS syntax ' + name)
    cells = run('custom-syntax', args=('-f', 'nanorc'),
                rc=b'syntax c "\\.c$"\ncolor red "int"\n')
    token(cells, 3, b'int', 1)
    token(cells, 5, b'return', None)
    print('PASS user syntax overrides built-in syntax')
    cells = run('extend-syntax', args=('-f', 'nanorc'),
                rc=b'extendsyntax c color cyan "main"\n')
    check_c(cells)
    token(cells, 3, b'main', 6)
    print('PASS extendsyntax augments built-in syntax')
    cells = run('buffer-switch', args=('-I',), following=('other.txt',), keys=b'\x18\x18',
                extra={'other.txt': SOURCE})
    token(cells, 3, b'int', None)
    print('PASS plain buffer has no leftover syntax color')
