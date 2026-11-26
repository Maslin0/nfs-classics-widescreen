# Keep a game running and execute steps written to cmd.txt; results go to res.txt. "quit" ends it.
# Steps: wN (sleep), s:name (screen grab if the game is foreground), key[*n], hold:key:sec, mclick, park,
#        mmove:dx:dy, mabs:X:Y (NFS5 menu cursor: reset to corner, then relative moves), setpos:X:Y, text:abc
# Usage: python gsrv.py <exe> <window title prefix> [args]
import subprocess, time, ctypes, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ui
u = ctypes.windll.user32
exe, title = sys.argv[1], sys.argv[2]
G = os.path.dirname(exe)
subprocess.run('taskkill /F /IM ' + os.path.basename(exe), shell=True, capture_output=True)
p = subprocess.Popen([exe] + sys.argv[3:], cwd=G)
D = os.path.dirname(os.path.abspath(__file__))
C, R = os.path.join(D, 'cmd.txt'), os.path.join(D, 'res.txt')
for f in (C, R):
    if os.path.exists(f): os.remove(f)
def gw():
    w = [x for x in ui.find_wins(p.pid) if x[2].startswith(title)]
    return w[0] if w else None
def fg_ok():
    w = gw(); return w is not None and u.GetForegroundWindow() == w[0]
def focus():
    if not fg_ok():
        w = gw()
        if w: u.SwitchToThisWindow(w[0], True); time.sleep(1)
    return fg_ok()
try:
    while p.poll() is None:
        time.sleep(0.3)
        if not os.path.exists(C): continue
        steps = open(C).read().split(); os.remove(C); out = []
        for s in steps:
            if s == 'quit': p.kill(); break
            if s.startswith('w') and s[1:].replace('.', '').isdigit(): time.sleep(float(s[1:])); continue
            if s.startswith('s:'):
                if focus(): ui.shot(os.path.join(D, s[2:] + '.png'), gw()[3])
                else: out.append('noshot')
                continue
            if not focus(): out.append('ABORT not foreground'); break
            if s.startswith('mmove:'):
                _, dx, dy = s.split(':')
                for i in range(10): u.mouse_event(1, int(int(dx) / 10), int(int(dy) / 10), 0, 0); time.sleep(0.02)
                time.sleep(0.3); continue
            if s.startswith('mabs:'):
                _, X, Y = s.split(':')
                for i in range(40): u.mouse_event(1, -60, -60, 0, 0); time.sleep(0.01)
                time.sleep(0.3)
                mx, my = round((int(X) - 240) / 1.62), round(int(Y) / 1.607)
                while mx or my:
                    sx = max(-2, min(2, mx)); sy = max(-2, min(2, my))
                    u.mouse_event(1, sx, sy, 0, 0); mx -= sx; my -= sy; time.sleep(0.004)
                time.sleep(0.4); continue
            if s.startswith('setpos:'):
                _, X, Y = s.split(':'); u.SetCursorPos(int(X), int(Y)); time.sleep(0.2); u.mouse_event(1, 1, 0, 0, 0); time.sleep(0.4); continue
            if s == 'mclick':
                u.mouse_event(2, 0, 0, 0, 0); time.sleep(0.35); u.mouse_event(4, 0, 0, 0, 0); time.sleep(0.5); continue
            if s.startswith('text:'):
                for ch in s[5:]:
                    for fl in (4, 6):
                        i = ui.INP(1, ui.KI(0, ord(ch), fl, 0, 0)); u.SendInput(1, ctypes.byref(i), ctypes.sizeof(i))
                    time.sleep(0.25)
                continue
            if s == 'park': u.SetCursorPos(1915, 5); time.sleep(0.3); continue
            if s.startswith('hold:'):
                _, name, sec = s.split(':'); ui.keydown(name); time.sleep(float(sec)); ui.keydown(name, True); continue
            name, _, cnt = s.partition('*')
            for i in range(int(cnt or 1)):
                if not fg_ok(): out.append('lost focus'); break
                ui.key(name, 0.1); time.sleep(0.5)
        out.append('done alive=%s' % (p.poll() is None))
        open(R, 'w').write('\n'.join(out))
finally:
    if p.poll() is None: p.kill()
