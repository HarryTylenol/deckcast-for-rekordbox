"""Download only the public C headers required to build against OBS Studio 33.0.1."""
import pathlib, posixpath, re, subprocess
from concurrent.futures import ThreadPoolExecutor
sdk = pathlib.Path('build/include')
sdk.mkdir(parents=True,exist_ok=True)
(sdk/'obsconfig.h').write_text('#pragma once\n#define OBS_INSTALL_PREFIX ""\n#define OBS_DATA_PATH "data"\n')
def fetch(name):
    assert re.fullmatch(r'[\w./-]+\.h',name) and not name.startswith(('/', '.')) and '..' not in name
    p=sdk/name
    if not p.exists():
        prefix='simd-everywhere/simde/v0.8.2/' if name.startswith('simde/') else 'obsproject/obs-studio/33.0.1/libobs/'
        result=subprocess.run(['curl','-fsSL','--max-time','20','--retry','2','https://raw.githubusercontent.com/'+prefix+name],capture_output=True)
        if result.returncode:
            print('Skipped conditional header:',name)
            return set()
        p.parent.mkdir(exist_ok=True,parents=True)
        p.write_bytes(result.stdout)
    return {posixpath.normpath(posixpath.join(posixpath.dirname(name),v)) for v in re.findall(r'^\s*#\s*include\s*"([\w./-]+\.h)"',p.read_text(encoding='utf-8'),re.M)}
todo={'obs-module.h','simde/x86/sse2.h'}
seen=set()
with ThreadPoolExecutor(5) as pool:
    while todo:
        seen |= todo
        todo=set().union(*pool.map(fetch,sorted(todo)))-seen
