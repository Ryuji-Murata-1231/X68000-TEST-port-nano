"""Record exact source and binary hashes for the local port."""
from pathlib import Path
import hashlib
import json
import sys
root=Path(sys.argv[1] if len(sys.argv)>1 else '/e/X68_DEV')
def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()
manifest={
    'retrieved_jst':'2026-12-01',
    'nano':{'version':'9.3','url':'https://nano-editor.org/dist/latest/nano-9.3.tar.xz',
            'sha256':sha(root/'sources/nano/nano-9.3.tar.xz'),
            'japanese_catalog_sha256':sha(root/'sources/nano/nano-9.3/po/ja.po'),
            'c_syntax_sha256':sha(root/'sources/nano/nano-9.3/syntax/c.nanorc')},
    'newlib_posix':{'url':'https://github.com/mirror/newlib-cygwin',
                    'revision':'1b7c72fdcc4bde7520407d2d3364146f04fb8312',
                    'local_patch_sha256':sha(Path('tools/prepare_regex.py')),
                    'build_flags':'-DNDEBUG; skip unreachable states/blocks and impossible word-boundary starts',
                    'files':{p.name:sha(p) for p in sorted((root/'sources/newlib-nano-posix').glob('*.[ch]'))}},
    'run68x':{'url':'https://github.com/kg68k/run68x',
              'revision':'fc28826dd795b1f0a3241f0b03fe2353e12e7233',
              'download_url':'https://github.com/kg68k/run68x/archive/refs/heads/main.tar.gz',
              'archive_sha256':sha(root/'sources/run68x-nano.tar.gz')},
    'binaries':{str(p):sha(p) for p in [Path('nano.x'),Path('tools/run68.exe')]}
}
Path('SOURCE-MANIFEST.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
