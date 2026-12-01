"""Bounded one-edit check on the same C source as the native benchmark."""
from pathlib import Path
import subprocess
import time

root = Path(__file__).resolve().parents[1]
work = root / 'test-results/perf-repro'
work.mkdir(exist_ok=True)
(work / 'sample.c').write_bytes((root / 'test-results/PERFSRC.C').read_bytes())
(work / 'keys.bin').write_bytes(b'a\x08\x18n')
runner = work / 'run68.exe'
runner.write_bytes((root / 'tools/run68.exe').read_bytes())
(work / 'run68.ini').write_text('[environment]\nNANO_KEYFILE=keys.bin\nLANG=ja_JP\n')
for name, editor in [('old', root / 'test-results/nano-before-speed.x'), ('new', root / 'nano.x')]:
    start = time.monotonic()
    try:
        result = subprocess.run([str(runner), str(editor), '-I', 'sample.c'], cwd=work,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=20)
        (work / (name + '.log')).write_bytes(result.stdout)
        print(name, result.returncode, time.monotonic() - start, flush=True)
    except subprocess.TimeoutExpired as error:
        (work / (name + '.log')).write_bytes(error.stdout or b'')
        print(name, 'TIMEOUT', flush=True)
