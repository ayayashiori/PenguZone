#!/usr/bin/env python3
"""[stalebuild] Launcher against a game that was not rebuilt after an update (test_stale_build.c), in a temporary folder, with stand-ins for the
game, the toolchain and the build.   python tools/launcher/test_stale_build.py [--shots <folder>]     --shots: the page as pictures (hidden window)"""
import os, shutil, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
LLVM = next(p for p in (os.environ.get('LLVM', ''), os.path.join(ROOT, '_toolchain/llvm-mingw/bin'), os.path.join(ROOT, '../wzm-recomp/_toolchain/llvm-mingw/bin')) if p and os.path.isdir(p))
CC = os.path.join(LLVM, 'x86_64-w64-mingw32-clang.exe'); LIBS = ['-luser32', '-lgdi32', '-ldwmapi', '-lshell32', '-lcomdlg32', '-lwinhttp', '-lole32', '-luuid']
GAME = '#include <stdio.h>\nint main(void) { FILE *f = fopen("started.txt", "w"); fclose(f); return 0; }\n'
PY = r'''#include <stdio.h>
#include <string.h>
#include <windows.h>
int main(int c, char **v) { int rc = 0; for (int i = 1; i < c; i++) if (strstr(v[i], "builder.py")) { Sleep(300); FILE *f = fopen("build_rc.txt", "r"); fscanf(f, "%d", &rc); fclose(f);
    puts("fake build"); if (!rc) CopyFileA("version.txt", "output\\WZM\\built_version.txt", FALSE); } return rc; }
'''
tmp = tempfile.mkdtemp(prefix='wzm_stale_'); G = os.path.join(tmp, 'output', 'WZM'); PD = os.path.join(tmp, '_toolchain', 'python'); os.makedirs(G); os.makedirs(PD); os.makedirs(os.path.join(tmp, 'tools'))
def cc(out, src, *a): subprocess.run([CC, '-O1', *a, '-o', out, src], check=True)
def w(n, t): open(os.path.join(tmp, n), 'w').write(t); return os.path.join(tmp, n)
try:
    w('tools/setup_toolchain.ps1', 'exit 0\n'); cc(os.path.join(G, 'wzm.exe'), w('g.c', GAME), '-w'); cc(os.path.join(PD, 'python.exe'), w('p.c', PY), '-w')
    exe = os.path.join(tmp, 't.exe'); subprocess.run([CC, '-O1', '-Wall', '-Wno-unused-function', '-municode', '-I', HERE, '-o', exe, os.path.join(HERE, 'test_stale_build.c'), *LIBS], check=True)
    if '--shots' in sys.argv:
        out = os.path.abspath(sys.argv[sys.argv.index('--shots') + 1]); os.makedirs(out, exist_ok=True); w('version.txt', '202612242012 WZM-RC63\n'); w('output/WZM/wzm_settings.ini', '[launcher]\nupdate_url=no-updates\n')
        subprocess.run([CC, '-O1', '-w', '-municode', '-mwindows', '-I', HERE, '-o', os.path.join(tmp, 'l.exe'), os.path.join(HERE, 'wzm_launcher.c'), *LIBS], check=True)
        si = subprocess.STARTUPINFO(); si.dwFlags = 1; si.wShowWindow = 0
        subprocess.run([os.path.join(tmp, 'l.exe')], cwd=tmp, env=dict(os.environ, WZM_LAUNCHER_SHOTS=out), startupinfo=si, timeout=60)
    rc = subprocess.run([exe], cwd=tmp, timeout=110).returncode
finally: shutil.rmtree(tmp, ignore_errors=True)
sys.exit(rc)
