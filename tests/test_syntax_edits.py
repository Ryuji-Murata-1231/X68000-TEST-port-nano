"""Compare display streams and saved bytes with generic-regex reference mode."""
from pathlib import Path
import subprocess
import shutil
import sys

root = Path(__file__).resolve().parents[1]
baseline = Path(sys.argv[1])
out = root/'test-results/syntax-edits'
out.mkdir(parents=True, exist_ok=True)
shutil.copy2(root/'tools/run68.exe', out/'run68.exe')
cases = [
    ('add-comment', b'int a;\nint b;\nreturn;\n', b'/*\x0e\x05*/\x0f\r\x18', (), None),
    ('cut-comment-undo-redo', b'/* open\nint hidden;\n*/\nint visible;\n',
     b'\x0e\x0e\x0b\x1bu\x1be\x0f\r\x18', (), None),
    ('preprocessor', b'#if X \\\n && Y\nint value;\n#endif\n', b'\x04\x1bu\x1be\x0f\r\x18', (), None),
    ('keywords', b'int main(void) { return 0x12; }\n', b'X\x1bu\x05 // TODO\x0f\r\x18', (), None),
    ('cp932', '/* 日本語 */ int value; // 末尾\nreturn 0;\n'.encode('cp932'),
     b'\x05!\x08\x1bu\x1be\x0f\r\x18', (), None),
    ('horizontal', b'const char *s = "'+b'ab'*140+b'"; return 0x1;\n', b'\x05\x01\x05\x18', (), None),
    ('softwrap', b'/* '+b'word '*65+b' */ int value;\n', b'\x05\x01\x05\x18', ('--softwrap',), None),
    ('custom-icolor', b'INT int Int;\n', b'\x05 x\x0f\r\x18', (),
     b'syntax "custom" "\\.c$"\nicolor red "[[:<:]]int[[:>:]]"\ncolor blue "x"\n'),
    ('custom-word-pair', b'TODO\nmiddle\nXXX\nfixme\n', b'X\x0e\x05!\x0f\r\x18', (),
     b'syntax "custom" "\\.c$"\n'
     b'color green start="[[:<:]](FIXME|TODO|XXX)[[:>:]]" end="[[:<:]](FIXME|TODO|XXX)[[:>:]]"\n'
     b'icolor cyan "[[:<:]](FIXME|TODO|XXX)[[:>:]]"\n'),
    ('extended', b'int main(void) { return 0; }\n', b'\x05\x01x\x0f\r\x18', (),
     b'extendsyntax c color cyan "main"\n'),
]
for index,(name,source,keys,args,rc) in enumerate(cases):
    # Every component must fit Human68k's 18-byte basename limit.
    work=out/('t%02d' % index)
    work.mkdir(exist_ok=True)
    (work/'keys.bin').write_bytes(keys)
    (out/'run68.ini').write_text('[environment]\nNANO_KEYFILE=keys.bin\nHOME=.\nLANG=C\n')
    if rc:(work/'nanorc').write_bytes(rc)
    results=[]
    for label,editor in [('old',baseline),('new',root/'nano.x')]:
        (work/'edit.c').write_bytes(source)
        result=subprocess.run([str(out/'run68.exe'),str(editor),*(['-f','nanorc'] if rc else ['-I']),
                               *args,'edit.c'],cwd=work,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=30)
        (work/(label+'.bin')).write_bytes(result.stdout)
        assert result.returncode==0,(name,label,result.stdout[-300:])
        results.append((result.stdout,(work/'edit.c').read_bytes()))
    assert results[0]==results[1],(name,'display or saved data differs')
    print('PASS syntax edit display/data '+name,flush=True)
