#!/usr/bin/env python3
"""[packupd] The CLASSIC MAPS code of the Windows launcher without a window, the network or the game (test_pack_updates.c). Everything happens in a
temporary folder.   python tools/launcher/test_pack_updates.py [--shots <folder>]     --shots: also the page as pictures (hidden window)"""
import hashlib, json, os, shutil, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
LLVM = next(p for p in (os.environ.get('LLVM', ''), os.path.join(ROOT, '_toolchain/llvm-mingw/bin'), os.path.join(ROOT, '../wzm-recomp/_toolchain/llvm-mingw/bin'), 'C:/wzm/wzm-recomp/_toolchain/llvm-mingw/bin') if p and os.path.isdir(p))
CC = os.path.join(LLVM, 'x86_64-w64-mingw32-clang.exe'); LIBS = ['-luser32', '-lgdi32', '-ldwmapi', '-lshell32', '-lcomdlg32', '-lwinhttp', '-lole32', '-luuid']
# stands in for wzm.exe --oldmap: build.txt = "<status line>|<error>", then "<size> <file>" for every file it makes
FAKE = r'''#include <stdio.h>
#include <string.h>
int main(int c, char **v) { char l[400]; FILE *f = fopen("ran.txt", "w"); fclose(f); f = fopen("build.txt", "r"); if (!f || c < 4) return 2;
    fgets(l, 400, f); l[strcspn(l, "\n")] = 0; char *e = strchr(l, '|'); *e++ = 0; FILE *s = fopen(v[3], "w"); fprintf(s, "%s\n%s\n", l, e); fclose(s); int good = l[0] == '2', n; char p[300];
    while (fscanf(f, "%d %299s", &n, p) == 2) { FILE *o = fopen(p, "wb"); while (n--) fputc('y', o); fclose(o); } return good ? 0 : 1; }
'''
tmp = tempfile.mkdtemp(prefix='wzm_packupd_'); G = os.path.join(tmp, 'output', 'WZM'); LOC = os.path.join(G, 'oldmap', 'local')
for d in (LOC, os.path.join(G, 'oldmap', 'work'), os.path.join(G, 'zone')): os.makedirs(d)
def w(p, t, mode='w'):
    with open(p, mode) as f: f.write(t)
try:
    pack = json.dumps({'files': [['plan.txt', 9], ['a.ops', 3]], 'plan': 'plan.txt'}).encode() + b'\nX $W/tmp\nabc'; w(os.path.join(LOC, 'p.bin'), pack, 'wb')
    def e(ref, files, out, **k): return {'ref': ref, 'name': ref, 'files': files, 'pack': 'p.bin', 'packSize': len(pack), 'packSha1': hashlib.sha1(pack).hexdigest(), 'download': 1, 'out': out, 'need': 1, **k}
    lst = {'v': 1, 'maps': [e('m', ['m.ff', 'shared.xpak'], 30)], 'maps2': [{'v': 2, **x} for x in (e('omni_clips', ['omni_clips.bin'], 8), e('bo6guns', ['f%d.bin' % i for i in range(534)], 1068), e('last', ['last.ff'], 1))]}
    w(os.path.join(LOC, 'oldmaps.json'), json.dumps(lst)); w(os.path.join(G, 'wzm_settings.ini'), '[launcher]\noldmap_zone=zone/\nupdate_url=no-updates\n')
    w(os.path.join(tmp, 'fake.c'), FAKE); subprocess.run([CC, '-O1', '-w', '-o', os.path.join(G, 'wzm.exe'), os.path.join(tmp, 'fake.c')], check=True)
    exe = os.path.join(tmp, 't.exe'); subprocess.run([CC, '-O1', '-Wall', '-Wno-unused-function', '-municode', '-I', HERE, '-o', exe, os.path.join(HERE, 'test_pack_updates.c'), *LIBS], check=True)
    rc = subprocess.run([exe, tmp], cwd=tmp).returncode
    if '--shots' in sys.argv:   # one row of each kind, with real numbers
        out = os.path.abspath(sys.argv[sys.argv.index('--shots') + 1]); Z = os.path.join(G, 'zone'); shutil.rmtree(Z); os.makedirs(Z); shutil.rmtree(os.path.join(G, 'oldmap', 'work'))
        for n in os.listdir(os.path.join(G, 'oldmap')):
            if n.startswith('installed_'): os.remove(os.path.join(G, 'oldmap', n))
        M = 10 ** 6; rows = [e('mp_a', ['mp_a.ff'], 5, name='SHIPMENT', download=33 * M), e('mp_nk', ['mp_nk.ff', 'mp_nk.txt'], 394 * M, name='NUKETOWN', download=276 * M, need=1367 * M), e('omni_clips', ['omni_clips.bin'], 238712, name='OMNIMOVEMENT ANIMATIONS'),
                 e('bo6guns', ['wzm_g.ff'], 2547 * M, name='BLACK OPS 6 GUNS', download=1751 * M, need=7870 * M), e('mp_big', ['mp_big.ff'], 9, name='TOO BIG FOR THIS DRIVE', download=9, need=9 * 10 ** 14)]
        for n, s in (('mp_a.ff', 5), ('mp_nk.ff', 9)): w(os.path.join(Z, n), b'x' * s, 'wb')
        w(os.path.join(LOC, 'oldmaps.json'), json.dumps({'v': 1, 'maps': rows}))
        subprocess.run([CC, '-O1', '-w', '-municode', '-mwindows', '-I', HERE, '-o', exe, os.path.join(HERE, 'wzm_launcher.c'), *LIBS], check=True)
        print('pictures in', out, flush=True); os.makedirs(out, exist_ok=True)
        si = subprocess.STARTUPINFO(); si.dwFlags = 1; si.wShowWindow = 0   # hidden
        subprocess.run([exe], cwd=tmp, env=dict(os.environ, WZM_LAUNCHER_SHOTS=out), startupinfo=si, timeout=120)
finally: shutil.rmtree(tmp, ignore_errors=True)
sys.exit(rc)
