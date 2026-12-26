#!/usr/bin/env python3
"""[packupd] The Windows launcher installs an old map pack, updates it to a new one (stopped once on the way), starts again and removes it: real packs,
the real builder, real downloads (about twice the map's download), a hidden window, no clicks. See test_pack_real.c. Needs about 2.5 GB in <work>.
    python tools/launcher/test_pack_real.py <work folder, new> <old list folder> <new list folder> <wzm.exe> <libgame.so> [ref] [file=sha256 ...]
file=sha256: these files of the new map must have this checksum (its first characters are enough)."""
import hashlib, json, os, shutil, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
LLVM = next(p for p in (os.environ.get('LLVM', ''), os.path.join(ROOT, '_toolchain/llvm-mingw/bin'), os.path.join(ROOT, '../wzm-recomp/_toolchain/llvm-mingw/bin'), 'C:/wzm/wzm-recomp/_toolchain/llvm-mingw/bin') if p and os.path.isdir(p))
work, old, new, exe, lib = [os.path.abspath(a) for a in sys.argv[1:6]]; rest = sys.argv[6:]; ref = rest.pop(0) if rest and '=' not in rest[0] else 'mp_mgl_nuketown'
if os.path.exists(work): sys.exit('the work folder is there already: ' + work)
G = os.path.join(work, 'output', 'WZM'); Z = os.path.join(G, 'zone'); pic = os.path.join(work, 'pictures')
for d in (os.path.join(G, 'oldmap', 'local'), Z, pic): os.makedirs(d)
shutil.copyfile(exe, os.path.join(G, 'mapbuild.exe')); shutil.copyfile(lib, os.path.join(G, 'libgame.so'))
with open(os.path.join(G, 'wzm_settings.ini'), 'w') as f: f.write('[launcher]\noldmap_zone=zone/\nupdate_url=no-updates\n')
t = os.path.join(work, 'launcher_selftest.exe')
subprocess.run([os.path.join(LLVM, 'x86_64-w64-mingw32-clang.exe'), '-O1', '-Wall', '-Wno-unused-function', '-municode', '-mwindows', '-I', HERE, '-o', t, os.path.join(HERE, 'test_pack_real.c'),
                '-luser32', '-lgdi32', '-ldwmapi', '-lshell32', '-lcomdlg32', '-lwinhttp', '-lole32', '-luuid'], check=True)
si = subprocess.STARTUPINFO(); si.dwFlags = 1; si.wShowWindow = 0; bad = 0   # hidden
def part(name): return subprocess.run([t], cwd=work, startupinfo=si, env=dict(os.environ, WZM_ST=name, WZM_ST_REF=ref, WZM_ST_OLD=old, WZM_ST_NEW=new, WZM_ST_PIC=pic)).returncode
def note(s):
    with open(os.path.join(work, 'selftest.txt'), 'a', encoding='utf-8') as f: f.write(s + '\n')
rc = part('first')
if rc == 0:
    m = next(x for x in (lambda j: j['maps'] + j.get('maps2', []))(json.load(open(os.path.join(new, 'oldmaps.json'), encoding='utf-8'))) if x['ref'] == ref)
    note('-- the files on the drive'); size = sum(os.path.getsize(os.path.join(Z, f)) for f in m['files']); bad += size != m['out']; note(('ok  ' if size == m['out'] else 'FAIL') + ' together as large as the list says: %d' % size)
    for a in rest:
        f, want = a.split('='); h = hashlib.sha256()
        with open(os.path.join(Z, f), 'rb') as r:
            for b in iter(lambda: r.read(1 << 22), b''): h.update(b)
        good = h.hexdigest().startswith(want); bad += not good; note('%s %s has the right checksum' % ('ok  ' if good else 'FAIL', f))
    extra = sorted(set(os.listdir(Z)) - set(m['files'])); note('     other files in the zone folder: ' + (', '.join(extra) or 'none'))
    rc = part('restarted')
note('PACKS FOR REAL OK' if not rc and not bad else 'PACKS FOR REAL FAILED'); sys.exit(rc or bad != 0)
