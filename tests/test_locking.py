"""Check actual m68000 editor lock creation, conflict prompts, and removal."""
from pathlib import Path
import shutil
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
out=root/'test-results'/'locking'
out.mkdir(parents=True,exist_ok=True)
shutil.copy2(root/'tools/run68.exe',out/'run68.exe')
(out/'run68.ini').write_text('[environment]\nNANO_KEYFILE=keys.bin\nLANG=C\nHOME=.\n')

def name_for(name):
    value=14695981039346656037
    for byte in name.lower().encode('ascii'):
        value=((value^byte)*1099511628211)&((1<<64)-1)
    return 'N%016X.LCK'%value

def run(work, filename, keys, args=('-G',), rc=False, code=0, label='console'):
    (work/'keys.bin').write_bytes(keys)
    if rc:(work/'nanorc').write_bytes(b'set locking\n')
    result=subprocess.run([str(out/'run68.exe'),str(root/'nano.x'),
                           *(['-f','nanorc'] if rc else ['-I']),*args,filename],
                          cwd=work,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=20)
    (work/(label+'.bin')).write_bytes(result.stdout)
    assert result.returncode==code,(filename,result.returncode,result.stdout[-300:])
    return result.stdout

def newwork():
    return Path(tempfile.mkdtemp(prefix='l',dir=out))

for filename in ('sample.c','noext','abcdefghijklmnopqr.cpp','a.c','a_c','a.h','input.swp'):
    work=newwork()
    (work/filename).write_bytes(b'original\n')
    lock=work/name_for(filename)
    # A deliberate scripted-input exhaustion exits outside nano's normal
    # cleanup, leaving a lock which we can inspect as a simulated stale lock.
    run(work,filename,b'',code=3,label='create')
    data=lock.read_bytes()
    assert len(data)==1024 and data[:2]==b'b0' and data[2:11]==b'nano 9.3\0'
    assert data[28:36]==b'Human68k' and data[68:74]==b'X68000'
    assert int.from_bytes(data[24:28],'little') not in (0,0xffffffff)
    assert data[108:].split(b'\0')[0].endswith(filename.encode())
    assert data[1007]==0
    assert not any(p.name.startswith('.') for p in work.iterdir())
    assert b'being edited' in run(work,filename,b'n\x18',label='decline')
    assert lock.read_bytes()==data
    run(work,filename,b'y\x18',label='accept')
    assert not lock.exists() and (work/filename).read_bytes()==b'original\n'
    print('PASS lock create/header/conflict/cleanup '+filename,flush=True)

work=newwork(); target=work/'sample.c'; target.write_bytes(b'original\n')
lock=work/name_for('sample.c')
run(work,'sample.c',b'X',code=3,label='modified')
assert lock.read_bytes()[1007]==0x55
run(work,'SAMPLE.C',b'\x03',label='cancel')
assert lock.exists() and target.read_bytes()==b'original\n'
run(work,'SAMPLE.C',b'y\x18',label='case')
assert not lock.exists()
print('PASS modified marker, cancellation, and case-insensitive alias',flush=True)

lock.write_bytes(b'preserve this ordinary file')
assert b'Bad lock file is ignored' in run(work,'sample.c',b'\x18',label='bad')
assert lock.read_bytes()==b'preserve this ordinary file'
lock.unlink()
print('PASS unrelated file with generated lock name is preserved',flush=True)

run(work,'sample.c',b'\x18',args=(),rc=True,label='rcfile')
assert not lock.exists()
run(work,'sample.c',b'',args=(),rc=True,code=3,label='rc-create')
assert lock.exists();lock.unlink()
print('PASS set locking enables lock creation and cleanup',flush=True)

run(work,'sample.c',b'\x18',args=(),label='disabled')
assert not lock.exists()
run(work,'sample.c',b'\x18',args=('-G','-v'),label='view')
assert not lock.exists()
print('PASS default-disabled and view mode',flush=True)
