"""Windows-only smoke test for the packaged plugin in a private libobs context."""
import ctypes as c
import os
from pathlib import Path
import sys
import tempfile
import zipfile

obs_path = Path(sys.argv[1]).resolve()
archive = Path(sys.argv[2]).resolve()
with tempfile.TemporaryDirectory() as tmp, os.add_dll_directory(str(obs_path.parent)):
    # Extract data only. Keep the DLL beside this build so Windows file locking
    # cannot interfere with temporary directory cleanup.
    with zipfile.ZipFile(archive) as z:
        dll = archive.parent / 'DeckCast.dll'
        assert dll.read_bytes() == z.read('DeckCast/bin/64bit/DeckCast.dll')
        for path in z.namelist():
            if path.startswith('DeckCast/data/locale/'):
                z.extract(path, tmp)
    obs = c.CDLL(str(obs_path))
    ptr, string = c.c_void_p, c.c_char_p
    obs.obs_startup.argtypes = [string, string, ptr]
    obs.obs_startup.restype = c.c_bool
    obs.obs_open_module.argtypes = [c.POINTER(ptr), string, string]
    obs.obs_init_module.argtypes = [ptr]
    obs.obs_init_module.restype = c.c_bool
    obs.obs_source_get_display_name.argtypes = [string]
    obs.obs_source_get_display_name.restype = string
    obs.obs_get_source_properties.argtypes = [string]
    obs.obs_get_source_properties.restype = ptr
    obs.obs_properties_get.argtypes = [ptr, string]
    obs.obs_properties_get.restype = ptr
    obs.obs_properties_destroy.argtypes = [ptr]
    obs.obs_shutdown.restype = None
    if not obs.obs_startup(b'en-US', None, None):
        raise RuntimeError('libobs startup failed')
    try:
        module = ptr()
        data = (Path(tmp) / 'DeckCast/data').as_posix().encode()
        rc = obs.obs_open_module(c.byref(module), dll.as_posix().encode(), data)
        if rc != 0 or not obs.obs_init_module(module):
            raise RuntimeError(f'Cannot load DeckCast, open code {rc}')
        source = b'deckscope_rb_dual'
        assert obs.obs_source_get_display_name(source).startswith(b'DeckCast')
        props = obs.obs_get_source_properties(source)
        assert props
        try:
            for name in (b'analysis', b'xml', b'span', b'background', b'reload'):
                assert obs.obs_properties_get(props, name), name
        finally:
            obs.obs_properties_destroy(props)
    finally:
        obs.obs_shutdown()
print('Windows libobs module and source properties passed')
