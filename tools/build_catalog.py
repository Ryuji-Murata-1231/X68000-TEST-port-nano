"""Compile nano's upstream ja.po to a CP932 C table (no target msgfmt needed).

The translations retain the license and translator credits of upstream ja.po.
Only the Japanese nplurals=1 form is supported by this generator/runtime.
"""
import ast
from collections import Counter
from pathlib import Path
import re
import sys


def read_po(path):
    entry, flags, field = {}, set(), None
    for line in path.read_text(encoding='utf-8').splitlines() + ['']:
        if not line.strip():
            if entry:
                yield entry, flags
            entry, flags, field = {}, set(), None
        elif line.startswith('#,'):
            flags.update(part.strip() for part in line[2:].split(','))
        elif line.startswith('#'):
            continue
        elif line.startswith('"'):
            if field is None:
                raise ValueError('PO continuation without field')
            entry[field] += ast.literal_eval(line)
        else:
            field, literal = line.split(' ', 1)
            if field not in ('msgid', 'msgid_plural', 'msgstr', 'msgstr[0]'):
                raise ValueError(f'Unsupported PO field: {field}')
            entry[field] = ast.literal_eval(literal)


# Consume complete printf directives, including literal %% and * widths.
DIRECTIVE = re.compile(r'%(?:[1-9][0-9]*\$)?[-+ #0\']*(?:\*|[0-9]+)?'
                       r'(?:\.(?:\*|[0-9]+))?(?:hh|ll|[hljztL])?[diouxXfFeEgGaAcspn%]')


def formats(text):
    return Counter(match.group() for match in DIRECTIVE.finditer(text))


def c_string(data):
    # Fixed-length octal escapes avoid compiler charset and CP932 '\\' issues.
    return '"' + ''.join(f'\\{byte:03o}' for byte in data) + '"'


def build(source, target):
    messages = {}
    for entry, flags in read_po(source):
        key = entry['msgid']
        if not key:
            if 'nplurals=1; plural=0;' not in entry['msgstr']:
                raise ValueError('Expected Japanese plural rule')
            continue
        value = entry.get('msgstr', entry.get('msgstr[0]', ''))
        if not value or 'fuzzy' in flags:
            continue
        if 'c-format' in flags:
            if formats(key) != formats(value):
                raise ValueError(f'Incompatible printf translation: {key!r}')
            if 'msgid_plural' in entry and formats(key) != formats(entry['msgid_plural']):
                raise ValueError(f'Incompatible plural format: {key!r}')
        if '\0' in key or '\0' in value:
            raise ValueError('Embedded NUL in catalog')
        messages[key.encode('utf-8')] = value.encode('cp932')
    if len(messages) < 500:
        raise ValueError('Incomplete Japanese catalog')
    # Keep this tag readable in Human68k's 80/96-column shortcut bars.
    # Also translate the two platform-specific notices from prepare.py.
    for key, value in {
        'Execute': '実行',
        'Job control is unavailable on Human68k': 'Human68k ではジョブ制御を利用できません',
        'External commands are unavailable on Human68k': 'Human68k では外部コマンドを実行できません',
        'FKey:Read': '読込',
        'FKey:Reflow': '整形',
        'FKey:PgUp': '前頁',
        'FKey:PgDn': '次頁',
        'FKey:Cut': '切取',
        'FKey:Paste': '貼付',
    }.items():
        messages[key.encode('utf-8')] = value.encode('cp932')
    comments = [line[2:] if line.startswith('# ') else ''
                for line in source.read_text(encoding='utf-8').split('msgid', 1)[0].splitlines()]
    result = '/* Generated from GNU nano po/ja.po; do not edit.\n'
    result += '\n'.join(' * ' + line.replace('*/', '* /') for line in comments) + '\n */\n'
    result += 'static const struct translation ja_messages[] = {\n'
    for key, value in sorted(messages.items()):
        result += '    {' + c_string(key) + ', ' + c_string(value) + '},\n'
    result += '};\n'
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(result, encoding='utf-8')
    print(f'Compiled {len(messages)} Japanese messages as CP932')


if __name__ == '__main__':
    build(*map(Path, sys.argv[1:]))
