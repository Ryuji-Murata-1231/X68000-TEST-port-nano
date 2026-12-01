"""Run the actual m68000 editor and verify persistent search/replace history."""
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
out = root / 'test-results' / 'history'
out.mkdir(parents=True, exist_ok=True)
shutil.copy2(root / 'tools/run68.exe', out / 'run68.exe')

def workdir():
    work = Path(tempfile.mkdtemp(prefix='h', dir=out))
    (work/'home').mkdir()
    return work

def run(name, work, keys, source=b'alpha needle omega\n', home='home', args=('-H',),
        expected=None, xdg=None, rc=None):
    (work/'edit.txt').write_bytes(source)
    (work/'keys.bin').write_bytes(keys)
    environment = '[environment]\nNANO_KEYFILE=keys.bin\nLANG=C\n'
    if home is not None: environment += 'HOME='+home+'\n'
    if xdg is not None: environment += 'XDG_DATA_HOME='+xdg+'\n'
    (out/'run68.ini').write_text(environment)
    if rc is not None: (work/'nanorc').write_bytes(rc)
    result = subprocess.run([str(out/'run68.exe'), str(root/'nano.x'),
                             *(['-f', 'nanorc'] if rc is not None else ['-I']),
                             *args, 'edit.txt'], cwd=work, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=20)
    (work/(name+'.bin')).write_bytes(result.stdout)
    assert result.returncode == 0, (name, result.returncode, result.stdout[-300:])
    assert (work/'edit.txt').read_bytes() == (source if expected is None else expected), name
    return result.stdout

work = workdir()
history = work/'home/etc/nano_history'
assert not history.parent.exists()
run('create', work, b'\x06needle\r\x18')
assert history.read_bytes() == b'needle\n\n\n\n'
assert sorted(p.name for p in (work/'home').iterdir()) == ['etc']
assert sorted(p.name for p in history.parent.iterdir()) == ['nano_history']
print('PASS create HOME/etc and nano_history; exact upstream format', flush=True)

run('reload', work, b'\x06\x10\r!\x0f\r\x18', expected=b'alpha !needle omega\n')
assert history.read_bytes() == b'needle\n\n\n\n'
print('PASS search history restored with Ctrl+P after restart', flush=True)

run('replace', work, b'\x1cneedle\rspare\ra\x0f\r\x18', source=b'needle\n',
    expected=b'spare\n', args=(), rc=b'set historylog\n')
assert history.read_bytes() == b'needle\n\nspare\n\n\n'
run('rereplace', work, b'\x1c\x10\r\x10\ra\x0f\r\x18', source=b'needle\n', expected=b'spare\n')
assert history.read_bytes() == b'needle\n\nspare\n\n\n'
print('PASS historylog option and persistent search/replacement histories', flush=True)

run('unchanged', work, b'\x18')
assert history.read_bytes() == b'needle\n\nspare\n\n\n'
print('PASS unchanged history preserved', flush=True)

other = workdir()
run('slash', other, b'\x06needle\r\x18', home='home\\', xdg='xdg')
assert (other/'home/etc/nano_history').read_bytes() == b'needle\n\n\n\n'
assert not (other/'xdg').exists()
print('PASS trailing backslash in HOME; XDG_DATA_HOME does not redirect history', flush=True)

trailing = workdir()
run('trailing', trailing, b'\x06needle\r\x18', home='home/')
assert (trailing/'home/etc/nano_history').read_bytes() == b'needle\n\n\n\n'
print('PASS trailing slash in HOME', flush=True)

japanese = workdir()
term = '日本'.encode('cp932')
source = '日本語\n'.encode('cp932')
run('japanese', japanese, b'\x06'+term+b'\r\x18', source=source)
run('jpreload', japanese, b'\x06\x10\r!\x0f\r\x18', source=source, expected=b'!'+source)
assert (japanese/'home/etc/nano_history').read_bytes() == term+b'\n\n\n\n'
print('PASS CP932 history saved and reloaded', flush=True)

disabled = workdir()
run('disabled', disabled, b'\x06needle\r\x18', args=())
assert not (disabled/'home/etc').exists()
print('PASS history remains opt-in', flush=True)

nohome = workdir()
run('nohome', nohome, b'\x06needle\r\x18', home=None, xdg='xdg')
assert not (nohome/'xdg').exists() and not (nohome/'home/etc').exists()
print('PASS missing HOME disables persistence without fallback directories', flush=True)

blocked = workdir()
(blocked/'home/etc').write_bytes(b'preserve this file')
stream = run('blocked', blocked, b'\x18')
assert (blocked/'home/etc').read_bytes() == b'preserve this file'
assert b'Problems with history file' in stream
print('PASS existing etc file is preserved and reported', flush=True)

positions = workdir()
run('positions', positions, b'\x0e\x18', source=b'one\ntwo\n', args=('-P',))
assert (positions/'home/etc/filepos_history').is_file()
assert not (positions/'home/etc/nano_history').exists()
run('posreload', positions, b'!\x0f\r\x18', source=b'one\ntwo\n', args=('-P',), expected=b'one\n!two\n')
print('PASS separate filepos_history shares HOME/etc and restores cursor', flush=True)
