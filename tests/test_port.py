"""Integration tests execute the real m68000 editor in run68x."""
import os
import pathlib
import subprocess
import tempfile
import shutil
import sys

root = pathlib.Path(__file__).resolve().parents[1]
out = root / 'test-results'
out.mkdir(exist_ok=True)
emulator = out / 'run68.exe'
shutil.copy2(root / 'tools/run68.exe', emulator)
default_language = {'LANG': 'ja_JP'} if '--japanese' in sys.argv else {}

def run(name, keys, args=(), initial=None, expected=None, setup=None, check=None,
        language=None, messages=(), absent=()):
    if default_language:
        name = 'ja-' + name
    variables = default_language if language is None else language
    (out / 'run68.ini').write_text('[environment]\nNANO_KEYFILE=keys.bin\n' +
                                   ''.join(f'{key}={value}\n' for key,value in variables.items()))
    work = out / name
    work.mkdir(exist_ok=True)
    target = work / 'edit.txt'
    if initial is not None:
        target.write_bytes(initial)
    elif target.exists():
        target.unlink()
    (work / 'keys.bin').write_bytes(keys)
    for filename,content in (setup or {}).items():
        (work / filename).write_bytes(content)
    env = dict(os.environ, NANO_KEYFILE='keys.bin')
    try:
        ignore=[] if any('--rcfile' in a for a in args) else ['-I']
        result = subprocess.run([str(emulator), str(root / 'nano.x'), *ignore, *args, 'edit.txt'],
                                cwd=work, env=env, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, timeout=20)
    except subprocess.TimeoutExpired as exc:
        (work / 'console.bin').write_bytes(exc.output or b'')
        raise
    (work / 'console.bin').write_bytes(result.stdout)
    if result.returncode:
        raise AssertionError(f'{name}: exit={result.returncode}, tail={result.stdout[-300:]!r}')
    if expected is not None:
        assert target.read_bytes() == expected, (name, target.read_bytes(), expected)
    for filename,content in (check or {}).items():
        assert (work/filename).read_bytes()==content, (name,filename)
    # These cases type ASCII only: reject incomplete Japanese UI characters.
    # CP932 typing cases can intentionally redraw an incoming lead byte alone.
    if name.startswith('locale-'):
        result.stdout.decode('cp932')
    for message in messages:
        assert message.encode('cp932') in result.stdout, (name, message)
    for message in absent:
        assert message.encode('cp932') not in result.stdout, (name, message)
    print(f'PASS {name} (exit 0)')

# ^O writes; Enter accepts filename; ^X exits.
run('create', b'Hello X68000!\x0f\r\x18', expected=b'Hello X68000!\n')
run('crlf', b'\x05!\x0f\r\x18', initial=b'hello\r\n', expected=b'hello!\r\n')
# Split a CRLF, a CP932 pair, and a NUL-containing line across 1 KiB reads.
block_input = (b'x' * 1023 + b'\r\n' + b'y' * 1022 + b'\x93\xfa' +
               b'\0' * 1024 + b'\r\nlast\0byte')
run('block-read', b'!\x0f\r\x18', args=('-L',), initial=block_input,
    expected=b'!' + block_input)
run('block-exact', b'!\x0f\r\x18', args=('-L',), initial=b'z' * 1024,
    expected=b'!' + b'z' * 1024)
# Cover empty lines, a very long split line, and successive saves of the
# same buffer. Encoded NULs at both ends must survive the first write.
binary_lines = b'\0ab\0\r\n\r\n' + b'x' * 9191 + b'\0\r\n\0end\0'
run('block-resave', b'!\x0f\r?\x0f\r\x18', args=('-L',), initial=binary_lines,
    expected=b'!?' + binary_lines)
mixed_lines = b'\r\n' + b'\n' * 1021 + b'\r\n' + b'\nlast\r'
run('block-raw', b'!\x0f\r\x18', args=('-L', '--noconvert'), initial=mixed_lines,
    expected=b'!' + mixed_lines)
run('cut-paste', b'\x0b\x15\x0f\r\x18', initial=b'one\ntwo\n', expected=b'one\ntwo\n')
run('undo-redo', b'X\x1bu\x1be\x0f\r\x18', initial=b'base\n', expected=b'Xbase\n')
run('no-final-newline', b'\x05!\x0f\r\x18', args=('-L',), initial=b'abc', expected=b'abc!')
run('sjis-delete', b'\x05\x08\x08\x0f\r\x18',
    initial='日本語A\n'.encode('cp932'), expected='日本\n'.encode('cp932'))
run('sjis-insert', '日本語'.encode('cp932')+b'\x0f\r\x18', expected='日本語\n'.encode('cp932'))
# Nano 9 uses ^F for forward search; ESC-R toggles regex at the prompt.
run('search', b'\x06beta\r!\x0f\r\x18', initial=b'alpha beta\n', expected=b'alpha !beta\n')
run('regex', b'\x06\x1brb.ta\r!\x0f\r\x18', initial=b'alpha beta\n', expected=b'alpha !beta\n')
run('replace', b'\x1cfoo\rbar\ra\x0f\r\x18', initial=b'foo foo\n', expected=b'bar bar\n')
run('help', b'\x07\x18\x18', initial=b'read only\n', expected=b'read only\n')
run('truncate', b'\x0b\x0f\r\x18', initial=b'one\ntwo\n', expected=b'two\n')
run('backup', b'\x05!\x0f\r\x18',args=('-B',),initial=b'old\r\n',expected=b'old!\r\n',check={'edit_txt.bak':b'old\r\n'})
run('nanorc', b'X\x0f\r\x18', args=('--rcfile=nanorc',), initial=b'int main() {}\n',expected=b'Xint main() {}\n',
    setup={'nanorc':b'set linenumbers\ninclude "*.nrc"\n','c.nrc':b'syntax "c" "\\.txt$"\ncolor green "int"\n'})
run('multibuffer', b'\x18\x18',args=('other.txt',),initial=b'first\n',expected=b'first\n',setup={'other.txt':b'second\n'})
run('browser', b'\x12\x14\x03\x03\x18',initial=b'browse\n',expected=b'browse\n')
run('ctrl-c-main', b'\x03X\x0f\r\x18', initial=b'base\n',expected=b'Xbase\n')
run('ctrl-c-search', b'\x06cancelled\x03X\x0f\r\x18',initial=b'base\n',expected=b'Xbase\n')
run('ctrl-c-save', b'X\x0f\x03Y\x0f\r\x18',initial=b'base\n',expected=b'XYbase\n')
run('fkeys-save-exit', b'X\x1bOR\r\x1bOQ', initial=b'base\n', expected=b'Xbase\n')
run('fkeys-search', b'\x1b[17~beta\r!\x1bOR\r\x1bOQ',
    initial=b'alpha beta\n', expected=b'alpha !beta\n')
run('fkeys-help', b'\x1bOP\x1bOQ\x1bOQ', initial=b'base\n', expected=b'base\n')
run('fkeys-cut-paste', b'\x1b[20~\x1b[21~\x1bOR\r\x1bOQ',
    initial=b'one\ntwo\n', expected=b'one\ntwo\n')
run('fkeys-rebind', b'\x1bORbeta\r!\x0f\r\x18', args=('--rcfile=nanorc',),
    initial=b'alpha beta\n', expected=b'alpha !beta\n',
    setup={'nanorc':b'bind F3 whereis main\n'})

if not default_language:
    run('locale-lang', b'X\x0f\r\x18', initial=b'base\n', expected=b'Xbase\n',
        language={'LANG':'ja_JP'}, messages=('ヘルプ', '終了', '書き込み', '1 行を書き込みました'))
    run('locale-messages', b'\x06cancel\x03\x18', initial=b'base\n', expected=b'base\n',
        language={'LANG':'en_US','LC_MESSAGES':'ja_JP.SJIS'}, messages=('検索', '取消'))
    run('locale-confirm', b'X\x18y\r', initial=b'base\n', expected=b'Xbase\n',
        language={'LANG':'ja_JP'}, messages=('変更されたバッファを保存しますか？', 'はい', 'いいえ'))
    run('locale-platform', b'\x14unused\r\x18', initial=b'base\n', expected=b'base\n',
        language={'LANG':'ja_JP'}, messages=('Human68k では外部コマンドを実行できません',))
    run('locale-list', b'\x18', language={'LANG':'en_US','LANGUAGE':'de:ja:en'}, messages=('ヘルプ',))
    run('locale-all-ja', b'\x18', language={'LANG':'en_US','LC_MESSAGES':'en_US','LC_ALL':'ja_JP.CP932'},
        messages=('ヘルプ',))
    run('locale-c', b'\x18', language={'LANG':'ja_JP','LC_ALL':'C','LANGUAGE':'ja'},
        messages=('Help',), absent=('ヘルプ',))
    run('locale-all-en', b'\x18', language={'LANG':'ja_JP','LC_ALL':'en_US'},
        messages=('Help',), absent=('ヘルプ',))
    run('locale-language-en', b'\x18', language={'LANG':'ja_JP','LANGUAGE':'en:ja'},
        messages=('Help',), absent=('ヘルプ',))
    run('locale-unknown', b'\x18', language={'LANG':'de_DE'}, messages=('Help',), absent=('ヘルプ',))
    for columns in (128, 100, 80, 40, 20):
        run(f'locale-width-{columns}', b'\x06\x03\x07\x18\x18',
            language={'LANG':'ja_JP','NANO_COLS':str(columns)}, initial=b'base\n', expected=b'base\n')
