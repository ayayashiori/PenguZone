#!/usr/bin/env python3
"""The launcher's CLASSIC MAPS page on the beta channel, tested without a beta account: builds test_beta_maps.c (the real
launcher code) into an existing install, serves a folder of recipes on 127.0.0.1 behind a made-up token, then checks a
wrong token (must be refused) and a real install of the maps from the game's CDN.

  python tools/launcher/test_beta_maps.py <install root (has output/WZM/wzm.exe)> <recipes folder with oldmaps.json> [ref ...]

  python tools/launcher/test_beta_maps.py --update <old recipes folder> <install root> <recipes folder>
      the update hint of omni_clips: installs the old file, then the newer list must offer Update, install it and show it as installed

APPDATA points to a folder of the test: no real key or token is read or changed."""
import http.server, os, subprocess, sys, threading
HERE = os.path.dirname(os.path.abspath(__file__)); TOKEN = 'launcher-map-test-only'
old = os.path.abspath(sys.argv.pop(2)) if sys.argv[1] == '--update' else ''
if old: sys.argv.pop(1)
root, rec, refs = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), sys.argv[3:]
new = rec
LLVM = next(p for p in (os.environ.get('LLVM', ''), os.path.join(HERE, '../../_toolchain/llvm-mingw/bin'), 'C:/wzm/wzm-recomp/_toolchain/llvm-mingw/bin') if os.path.isdir(p))
seen = []
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        name = os.path.basename(self.path.split('?')[0]); p = os.path.join(rec, name)
        code = 401 if self.headers.get('Authorization') != 'Bearer ' + TOKEN else 200 if os.path.isfile(p) and name != 'update.json' else 404
        body = open(p, 'rb').read() if code == 200 else b'no'
        seen.append((code, name)); self.send_response(code); self.send_header('Content-Length', str(len(body))); self.end_headers(); self.wfile.write(body)
srv = http.server.ThreadingHTTPServer(('127.0.0.1', 8377), H); threading.Thread(target=srv.serve_forever, daemon=True).start()
exe = os.path.join(root, 'test_beta_maps.exe'); out = os.path.join(root, 'test_beta_maps.txt'); app = os.path.join(root, 'test_appdata')
subprocess.run([os.path.join(LLVM, 'x86_64-w64-mingw32-clang.exe'), '-O1', '-Wall', '-municode', '-mwindows', '-I', HERE, '-o', exe, os.path.join(HERE, 'test_beta_maps.c'),
                '-luser32', '-lgdi32', '-ldwmapi', '-lshell32', '-lcomdlg32', '-lwinhttp'], check=True)
os.makedirs(os.path.join(app, 'WZM Recomp'), exist_ok=True); rc = 0
if old: refs = ['omni_clips']
for phase, tok in ((('ok', TOKEN), ('update', TOKEN)) if old else (('denied', 'wrong'), ('ok', TOKEN))):
    rec = old if old and phase == 'ok' else new
    open(os.path.join(app, 'WZM Recomp', 'beta_token.txt'), 'w').write(tok + '\n'); seen.clear()
    r = subprocess.run([exe, root, out, TOKEN, phase] + refs, cwd=root, env=dict(os.environ, APPDATA=app)); rc |= r.returncode
    print('--', phase, 'exit', r.returncode); print(open(out, encoding='utf-8', errors='replace').read().strip()); print('server:', seen, flush=True)
os.remove(exe); sys.exit(1 if rc else 0)
