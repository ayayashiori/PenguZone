#!/usr/bin/env python3
"""[stalebuild] The Linux launcher (tools/launcher_linux.py) against a game that was not rebuilt after an update: its own refresh / rebuild_stale /
play / install / update without a window; what it would run is only noted. Runs on Linux and Windows.   python tools/launcher/test_stale_build_linux.py"""
import os, shutil, sys, tempfile, types
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import launcher_linux as L
tmp = tempfile.mkdtemp(prefix='wzm_stale_lx_'); G = os.path.join(tmp, 'output', 'WZM'); os.makedirs(G)
L.ROOT, L.GAME, L.INI = tmp, G, os.path.join(G, 'wzm_settings.ini'); fails = 0
def ok(c, m):
    global fails
    print('ok  ' if c else 'FAIL', m); fails += not c
def w(p, t): open(os.path.join(tmp, p), 'w', encoding='utf-8').write(t)
boxes, started = [], []
L.messagebox = types.SimpleNamespace(showinfo=lambda t, m: boxes.append(m), showerror=lambda t, m: boxes.append(m))
L.subprocess = types.SimpleNamespace(Popen=lambda *a, **k: started.append(a), DEVNULL=-3, PIPE=-1, STDOUT=-2, SubprocessError=OSError)
cls = next(c for c in vars(L).values() if isinstance(c, type) and hasattr(c, 'rebuild_stale'))
class T(cls):
    def __init__(self): self.busy = False; self.autotried = False; self.upd = 3; self.upd_ver = ''; self.runs = []; self.lines = []; self.picks = 0; self.choice = None; self.ini = L.Ini(L.INI)
    def schedule(self, *a): pass
    def render(self, *a): pass
    def load_notes(self): pass
    def say(self, s): self.lines.append(s)
    def run_steps(self, steps, after=None, step=0): self.runs.append((steps, after))
    def pick_file(self, *a): self.picks += 1; return self.choice
def start(built, apks='game.apks', upd=3, log=''):
    w('output/WZM/wzm_settings.ini', '[launcher]\napks=%s\n' % os.path.join(tmp, apks)); w('output/build_log.txt', log); p = os.path.join(G, 'built_version.txt')
    if built: w('output/WZM/built_version.txt', built)
    elif os.path.exists(p): os.remove(p)
    boxes.clear(); started.clear(); t = T(); t.upd = upd; t.refresh(); t.rebuild_stale(); return t
def builds(t): return any('builder.py' in str(s) for r in t.runs for s in r[0])
try:
    N = '202612242012 WZM-Linux-RC8\n'; w('version.txt', N); w('output/WZM/wzm', 'x'); w('game.apks', 'x')
    t = start(None, log='[1/2] a.c\ncould not compile rec_0001.c\n'); ok(t.stale and builds(t) and any('could not compile' in l for l in t.lines), 'old game: rebuilds by itself at the start and says why the last try ended')
    t = start(None, upd=2); ok(t.stale and not t.runs, 'a newer build on the server comes first')
    t.play(); ok(len(boxes) == 1 and builds(t) and not started, 'PLAY: one sentence, then the rebuild, never the old game')
    t = start(None, 'gone.apks'); ok(t.picks == 1 and len(boxes) == 1 and not t.runs, 'missing .apks: one sentence, then the file window; Cancel builds nothing')
    t.rebuild_stale(); ok(t.picks == 1, 'not asked twice in one start'); t.choice = os.path.join(tmp, 'game.apks'); t.install(); ok(builds(t), 'file chosen: it builds')
    t = start(N); ok(not t.stale and not t.runs, 'right version: quiet'); t.play(); ok(len(started) == 1 and not boxes, 'PLAY starts the game')
    t = start('202612171143 WZM-Linux-RC7\n'); ok(t.stale and builds(t), 'the version before: rebuild')
    t = start(N, 'gone.apks'); t.runs.clear(); t.update(); f = t.runs[0][0][1][1]; w('output/WZM/update_state.txt', 'updated 1 x'); t.q = types.SimpleNamespace(put=lambda x: t.lines.append(x[1]))
    ok(f(10) is None and t.restart_after, 'an update without the .apks: the new launcher starts all the same'); os.remove(os.path.join(G, 'wzm')); t = start(None); ok(not t.stale and not t.runs, 'nothing installed: quiet')
finally: shutil.rmtree(tmp, ignore_errors=True)
print('FAILED' if fails else 'PASSED', 'stale build launcher (Linux)'); sys.exit(fails)
