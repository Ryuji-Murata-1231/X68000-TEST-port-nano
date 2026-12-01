"""Target-side differential tests for C syntax rule acceleration."""
from pathlib import Path
import random
import subprocess
import re
import sys
from concurrent.futures import ThreadPoolExecutor, as_completed

root = Path(__file__).resolve().parents[1]
out = root / 'test-results' / 'syntax-fast'
out.mkdir(parents=True, exist_ok=True)
# Windows and MSYS Python must enable the same reviewed catalog rules.
catalog = (root/'build/c.nrc').read_bytes().replace(b'\r\n', b'\n')
tables = []
for ending, data in [('lf', catalog), ('crlf', catalog.replace(b'\n', b'\r\n'))]:
    source = out/('catalog-'+ending+'.nrc')
    target = out/('table-'+ending+'.h')
    source.write_bytes(data)
    subprocess.run([sys.executable, str(root/'tools/build_syntax_fast.py'),
                    str(source), str(target)], cwd=root, check=True,
                   stdout=subprocess.PIPE)
    tables.append(target.read_bytes().replace(b'\r\n', b'\n'))
built_table = (root/'build/syntax_fast_table.h').read_bytes().replace(b'\r\n', b'\n')
assert tables[0] == tables[1] == built_table, 'Catalog newline formats change rule selection'
print('PASS syntax generator: LF and CRLF produce identical rule tables', flush=True)
words = '''bool char double enum float int long short unsigned signed struct union void
int8_t uint64_t u_int32_t int_fast16_t uint_least64_t int128_t lower_name_t lower2_t
alignas alignof auto const consteval constexpr constinit extern inline register restrict
sizeof static static_assert thread_local typedef typeof typeof_unqual volatile
_Alignas _Atomic _BitInt _Bool _Complex _Decimal32 _Generic _Imaginary _Noreturn
_Static_assert _Thread_local class explicit final friend mutable namespace override
private protected public template this typename using virtual char8_t wchar_t
const_cast dynamic_cast reinterpret_cast static_cast decltype export import module
noexcept requires typeid if else for while do switch case default try throw catch
operator new delete break continue goto return co_return true false nullptr
TODO FIXME XXX MAX_VALUE int_value UINT32_T 0x12AF 0B01 0xF'F 0xF'G 0x1'' 0B0'1''
__attribute__((aligned)) __asm__'''.split()
corpus = [b'', b' ', b'\t', b'\n', b'/*', b'*/', b'//"x', b'"a\\"b"', b"'\\xFF'",
          b'#if X\\', b' #define X', b':\t', b'word:\n', b'foo\n#if X', b'x \nword', b'x\x93\xfa int',
          'ソフト int 日本語 return;'.encode('cp932')]
directives = (b'if ifdef ifndef elif elifdef elifndef error pragma warning '
              b'define else embed endif include include_next line undef').split()
for directive in directives:
    corpus.extend([b'#'+directive, b' \t# \t'+directive+b'(x)',
                   b'#'+directive+b'_more', b'#'+directive+b'2',
                   b'#'+directive.upper(), b'x\n\t#'+directive+b'\n',
                   b'#'+directive+'日本'.encode('cp932')])
corpus.extend([b'#', b'  \t# \t', b'\t \t', b'#\n', b'# \ntrailing',
               b'x#if', b'#\x0bif', b'\r#if', b'##include', b'#include-next',
               b'#if\x83\x5c', b'\x93\xfa#if', b'# \x93\xfa', b'#elifn', b'#include_ne'])
for word in words:
    for prefix, suffix in [('', ''), ('(', ')'), ('x', '_x'), ('_', '2'), ('\n', '\n')]:
        corpus.append((prefix + word + suffix).encode('ascii'))
rng = random.Random(68000)
for slashes in range(1, 9):
    corpus.extend([b'"a'+b'\\'*slashes+b'"tail" end',
                   b'"a'+b'\\'*slashes+b'"tail',
                   b'# include <a'+b'\\'*slashes+b'"b> "tail"'])
for include in (b'#include <>', b'#include <x>', b'#include_next <x>',
                b'# include\t<x"y>', b'#include <unterminated',
                b'"unclosed #include <valid>', b'"x"#include <y>',
                b'#include <a\nb>', b'"a\nb"', b'""', b'"'):
    corpus.append(include)
for i in range(120):
    corpus.append(bytes(rng.choice(b'abc \\"#<>\t\n') for _ in range(i % 61)))
alphabet = b'abcINT_019\t\n /:*\\\'"#=;'+bytes([0x81,0x93,0xfa,0xa6])
for i in range(100):
    corpus.append(bytes(rng.choice(alphabet) for _ in range(i % 73)))
for size in (64,300,900):
    corpus.extend([b'/* '+b'word '*size+b' */ int value;',
                   b'\t#if '+b'A && '*size+b'X\\',
                   b'A'*size+b' int uint_least64_t 0xF\'F TODO'])
for path in [root/'test-results/REALSC.C', root/'test-results/SCROLL.C']:
    if path.exists():
        corpus.extend(path.read_bytes().splitlines()[::8])
header = 'static const char *corpus[] = {\n'
header += ',\n'.join(' "'+''.join('\\%03o' % byte for byte in text)+'"' for text in corpus)+'\n};\n'
(root/'build/syntax_corpus.h').write_text(header, encoding='ascii')
command = ['m68k-xelf-gcc', '-m68000', '-O2', '-g', '-Wall', '-Wextra', '-Iport', '-Ibuild',
           'tests/syntax_compare.c', 'port/syntax_fast.c',
           *['build/posix-'+part+'.o' for part in ('regcomp','regexec','regerror','regfree')],
           '-o', str(out/'compare.x')]
result = subprocess.run(command, cwd=root, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
(out/'build.log').write_bytes(result.stdout)
assert result.returncode == 0, result.stdout[-3000:]
mutable = subprocess.run([str(root/'tools/run68.exe'), str(out/'compare.x'), 'mutable'], cwd=root,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
(out/'mutable.log').write_bytes(mutable.stdout)
assert mutable.returncode == 0, mutable.stdout[-3000:]
print(mutable.stdout.decode('ascii').strip(), flush=True)
patterns = int(re.search(r'#define X68_SYNTAX_PATTERNS (\d+)', (root/'build/syntax_fast_table.h').read_text())[1])
def compare(pattern):
    result = subprocess.run([str(root/'tools/run68.exe'), str(out/'compare.x'), str(pattern)], cwd=root,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
    (out/('pattern-%02d.log' % pattern)).write_bytes(result.stdout)
    assert result.returncode == 0, (pattern,result.stdout[-3000:])
    return pattern,result.stdout
logs = {}
with ThreadPoolExecutor(max_workers=4) as pool:
    for future in as_completed([pool.submit(compare, p) for p in range(patterns)]):
        pattern, output = future.result()
        logs[pattern] = output
        print('rule %02d: ' % pattern + output.decode('ascii').strip(), flush=True)
(out/'compare.log').write_bytes(b''.join(logs[p] for p in range(patterns)))
print('PASS all %d C expressions against target Newlib regex' % patterns)
