"""Exercise the manifest inside the ZIP emitted by the release packager. No game data."""
from pathlib import Path
import ctypes
import hashlib
import json
import os
import platform
import subprocess
import sys
import tempfile
import time
import zipfile

package, = Path(os.environ["RUNNER_TEMP"], "package").glob("*.zip")
windows = platform.system() == "Windows"
manifest_source = Path("recomplauncher.json").read_bytes()
with tempfile.TemporaryDirectory(prefix="PSModern verificação ") as tmp:
    root = Path(tmp)
    with zipfile.ZipFile(package) as archive:
        assert archive.testzip() is None
        assert not any(name.lower().endswith((".sms", ".sav")) for name in archive.namelist())
        if windows:
            archive.extractall(root)
        else:
            subprocess.run(["ditto", "-x", "-k", package, root], check=True)
    install, = root.iterdir()
    manifest = (install / "recomplauncher.json").read_bytes()
    assert manifest == manifest_source
    info = json.loads(manifest)
    exe, = [install / p for p in info["start"]["program"] if (install / p).is_file()]
    env = os.environ.copy()
    if windows:
        env["PATH"] = str(Path(os.environ["SystemRoot"], "System32"))
    profile = root / "perfil isolado"
    profile.mkdir()
    env["APPDATA"] = str(profile)
    assert subprocess.check_output([exe, "--version"], env=env).strip() == b"PSModern 1.6.0"
    if not windows:
        subprocess.run(["codesign","--verify","--strict",install / "PSModern.app"],check=True)
        subprocess.run(["lipo",exe,"-verify_arch","arm64","x86_64"],check=True)
    # Only an empty file; the game's exact size diagnostic proves that argv[1] reached this file.
    chosen = root / "Cartucho de João çã.sms"
    chosen.touch()
    args = [arg.replace("{input:game}",str(chosen)) for arg in info["start"]["args"]]
    assert args == [str(chosen)]
    for kind, args in [("manifest",args),("standalone",[])]:
        log = root / (kind + ".log")
        with log.open("wb") as stderr:
            process = subprocess.Popen([exe,*args],cwd=install,env=env,stdout=stderr,stderr=stderr)
            try:
                if kind == "manifest":
                    for _ in range(100):
                        if b"Wrong ROM size: expected 512 KiB." in log.read_bytes(): break
                        if process.poll() is not None: break
                        time.sleep(.2)
                    assert b"Wrong ROM size: expected 512 KiB." in log.read_bytes(), log.read_text(errors="replace")
                    print("Selected file reached PSModern as one argument with spaces and accents.")
                elif windows:
                    from ctypes import wintypes
                    ctypes.windll.user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND,ctypes.POINTER(wintypes.DWORD)]
                    ctypes.windll.user32.GetWindowTextW.argtypes = [wintypes.HWND,wintypes.LPWSTR,ctypes.c_int]
                    ctypes.windll.user32.GetClassNameW.argtypes = [wintypes.HWND,wintypes.LPWSTR,ctypes.c_int]
                    ctypes.windll.user32.IsWindowVisible.argtypes = [wintypes.HWND]
                    titles=[]
                    def visit(hwnd, unused):
                        owner=ctypes.c_ulong()
                        ctypes.windll.user32.GetWindowThreadProcessId(hwnd,ctypes.byref(owner))
                        if owner.value == process.pid and ctypes.windll.user32.IsWindowVisible(hwnd):
                            title=ctypes.create_unicode_buffer(512)
                            cls=ctypes.create_unicode_buffer(512)
                            ctypes.windll.user32.GetWindowTextW(hwnd,title,len(title))
                            ctypes.windll.user32.GetClassNameW(hwnd,cls,len(cls))
                            titles.append((cls.value, title.value))
                        return True
                    callback=ctypes.WINFUNCTYPE(ctypes.c_bool,ctypes.c_void_p,ctypes.c_void_p)(visit)
                    for _ in range(80):
                        ctypes.windll.user32.EnumWindows(callback,0)
                        if any(cls=="#32770" and title=="Choose your Phantasy Star ROM" for cls,title in titles): break
                        time.sleep(.25)
                    assert any(cls=="#32770" and title=="Choose your Phantasy Star ROM" for cls,title in titles),set(titles)
                    print("Standalone startup displayed the native PSModern file dialog.")
                else:
                    time.sleep(5)
                    sample=root/"standalone-sample.txt"
                    subprocess.run(["sample",str(process.pid),"1","-file",sample],check=True)
                    trace=sample.read_text(errors="replace")
                    assert "pick_file" in trace or "runModal" in trace or "NSOpenPanel" in trace, "Native file picker not observed"
                    print("Standalone startup entered the macOS modal file picker.")
            finally:
                if process.poll() is None: process.kill()
                process.wait(timeout=10)
    print(package.name, hashlib.sha256(package.read_bytes()).hexdigest())
