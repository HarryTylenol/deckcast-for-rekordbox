"""Build Windows x64 with LLVM-MinGW and verify imports against OBS Studio."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys
import zipfile

root = Path(__file__).resolve().parents[1]
os.chdir(root)
out = Path('build/windows')
out.mkdir(exist_ok=True, parents=True)
parser = argparse.ArgumentParser()
parser.add_argument('--obs', type=Path, default=Path('build/obs.dll'))
args = parser.parse_args()
if not args.obs.is_file():
    parser.error('Pass --obs with the path to OBS Studio 33.0.1 x64 bin/64bit/obs.dll')
prefix = 'x86_64-w64-mingw32-'
def exports(path):
    info = subprocess.check_output(['llvm-readobj', '--coff-exports', str(path)], text=True)
    if 'Format: COFF-x86-64' not in info:
        raise ValueError(f'Expected an x64 DLL: {path}')
    return set(re.findall(r'  Name: (\S+)', info))

imports = set(Path('windows/obs.def').read_text().splitlines()[2:])
missing = imports - exports(args.obs)
if missing:
    raise RuntimeError(f'Missing OBS functions: {missing}')
subprocess.run([sys.executable,'headers.py'], check=True)
subprocess.run([prefix+'dlltool','-d','windows/obs.def','-l',out/'libobs.a'],check=True)
common = [prefix+'clang++','-std=c++17','-O2','-Wall','-Wextra','-static','-s','-isystem','build/include']
libs = ['-lgdiplus','-lole32','-loleaut32','-luuid','-lshlwapi','-lxmllite','-lshell32']
dll = out/'DeckCast.dll'
subprocess.run(common+['-shared','windows/DeckCast.cpp','windows/exports.def',out/'libobs.a',*libs,'-o',dll],check=True)
assert exports(dll)==set(Path('windows/exports.def').read_text().splitlines()[1:])
test = out/'Tests.exe'
subprocess.run(common+['windows/Tests.cpp',*libs,'-o',test],check=True)
if os.name=='nt':
    subprocess.run([test],check=True)
else:
    print('Cross build only. Run Tests.exe on Windows to check UI Automation and GDI+.')
archive = out/'DeckCast-Windows-x64-preview.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
    z.write(dll,'DeckCast/bin/64bit/DeckCast.dll')
    z.write('windows/INSTALL.md','INSTALL.md')
    z.write('LICENSE','LICENSE')
    for locale in sorted(Path('windows/locale').glob('*.ini')):
        z.write(locale,'DeckCast/data/locale/'+locale.name)
print(archive)
if os.name=='nt':
    subprocess.run([sys.executable,'windows/hostcheck.py',args.obs,archive],check=True)
