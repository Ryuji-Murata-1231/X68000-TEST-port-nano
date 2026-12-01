"""Embed nano's C/C++ syntax with explicit Human68k/Newlib adaptations.

The input is the unmodified GNU nano release's syntax/c.nanorc (GPL-3.0-or-later).
No external syntax file or writable temporary directory is needed at runtime.
"""
import json
from pathlib import Path
import sys


def build(source, target):
    text = source.read_text(encoding='utf-8')
    lines = text.splitlines()
    syntax = [index for index, line in enumerate(lines) if line.startswith('syntax ')]
    if len(syntax) != 1 or not lines[syntax[0]].startswith('syntax c '):
        raise ValueError('Unexpected upstream C syntax')
    # Human68k filenames are case insensitive; the shell often supplies capitals.
    lines[syntax[0]] = r'syntax c "\.([cChH]([pP][pP]|[xX][xX])?|[cC][cC]|[cC]\+\+|[cC][uU]|[hH][hH]|[iI][iI]?)$"'
    text = '\n'.join(lines) + '\n'
    # Henry Spencer's Newlib regex uses BSD word boundaries rather than GNU's.
    text = text.replace(r'\<', '[[:<:]]').replace(r'\>', '[[:>:]]')
    text = text.replace(r'\`', '^').replace(r"\'", '$')
    # The logical 8-color interface has no extended "pink" entry.
    text = text.replace('color pink ', 'color brightmagenta ')
    if not text.isascii():
        raise ValueError('Review the encoding of the upstream C syntax')
    result = '/* Generated from GNU nano syntax/c.nanorc. GPL-3.0-or-later. */\n'
    result += '#define X68_BUILTIN_C_NAME "<builtin:c>"\n'
    result += 'static const char x68_builtin_c[] =\n'
    result += '\n'.join('    ' + json.dumps(line + '\n') for line in text.splitlines())
    result += ';\n'
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(result, encoding='utf-8')
    # Keep a readable nanorc version beside the generated header for inspection.
    target.with_name('c.nrc').write_text(text, encoding='ascii')
    print('Embedded GNU nano C/C++ syntax (Newlib word boundaries, basic colors)')


if __name__ == '__main__':
    build(*map(Path, sys.argv[1:]))
