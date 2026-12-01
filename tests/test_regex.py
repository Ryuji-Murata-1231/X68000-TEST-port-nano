"""Compare the actual m68000 regex engine with its unmodified source."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
original = Path(sys.argv[1])
out = root / 'test-results' / 'regex'
out.mkdir(parents=True, exist_ok=True)
results = []
for name, source in [('original', original), ('optimized', root / 'build/posix')]:
    target = out / (name + '.x')
    command = ['m68k-xelf-gcc', '-m68000', '-O2', '-DNDEBUG', '-D_GNU_SOURCE',
               '-D_POSIX2_RE_DUP_MAX=255', '-I' + str(source),
               str(root / 'tests/regex_compare.c'),
               *[str(source / (part + '.c')) for part in ['regcomp', 'regexec', 'regerror', 'regfree']],
               '-o', str(target)]
    build = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    (out / (name + '-build.log')).write_bytes(build.stdout)
    assert build.returncode == 0, build.stdout.decode(errors='replace')[-3000:]
    result = subprocess.run([str(root / 'tools/run68.exe'), str(target)], cwd=out,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=20)
    (out / (name + '.log')).write_bytes(result.stdout)
    assert result.returncode == 0, (name, result.returncode, result.stdout[-500:])
    results.append(result.stdout)
assert results[0] == results[1], 'Regex results differ: see test-results/regex/*.log'
print('PASS regex: original and optimized engines agree on ERE/BRE, captures, backrefs, newline, STARTEND')
