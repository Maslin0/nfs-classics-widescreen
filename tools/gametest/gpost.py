# Start a game focused, send keys to its window with PostMessage (no global input), save GL frames.
# Usage: python gpost.py <exe> <title prefix> <shot-request-file> <shot-bmp> step...
#   steps: key names (enter, esc, up, down, left, right, space, letters), wN, s:name (frame dump), hold:key:sec
import subprocess, time, sys, ctypes, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ui
u = ctypes.windll.user32
exe, title, req, bmp = sys.argv[1:5]
G = os.path.dirname(exe); D = os.path.dirname(os.path.abspath(__file__))
VK = {'enter': 0x0D, 'esc': 0x1B, 'up': 0x26, 'down': 0x28, 'left': 0x25, 'right': 0x27, 'space': 0x20}
p = subprocess.Popen([exe], cwd=G); t = time.time(); w = None
while time.time() - t < 15 and not w:
    w = [x for x in ui.find_wins(p.pid) if x[2].startswith(title)]; time.sleep(0.05)
if not w: print('no window', [x[2] for x in ui.find_wins(p.pid)]); p.kill(); sys.exit(1)
h = w[0][0]; u.SwitchToThisWindow(h, True)
def post(s, down=True):
    vk = VK.get(s, ord(s.upper()) if len(s) == 1 else 0); sc = ui.SC[s]; ext = (1 << 24) if s in ui.EXT else 0
    if down: u.PostMessageW(h, 0x100, vk, 1 | (sc << 16) | ext)
    else: u.PostMessageW(h, 0x101, vk, 1 | (sc << 16) | ext | (3 << 30))
for s in sys.argv[5:]:
    if p.poll() is not None: print('DIED', hex(p.poll() & 0xffffffff), 'before', s); break
    if s.startswith('w'): time.sleep(float(s[1:])); continue
    if s.startswith('s:') and req == '-':
        if u.GetForegroundWindow() == h: ui.shot(os.path.join(D, s[2:] + '.png'), ui.find_wins(p.pid)[0][3])
        else: print('not foreground', s)
        continue
    if s.startswith('s:'):
        open(os.path.join(G, req), 'w').close(); t0 = time.time()
        while os.path.exists(os.path.join(G, req)) and time.time() - t0 < 5: time.sleep(0.1)
        time.sleep(0.5)
        try:
            from PIL import Image
            Image.open(os.path.join(G, bmp)).save(os.path.join(D, s[2:] + '.png')); os.remove(os.path.join(G, bmp))
        except Exception as e: print('noshot', s, e)
        continue
    if s.startswith('click:'):
        _, x, y = s.split(':'); lp = int(x) | (int(y) << 16)
        u.PostMessageW(h, 0x200, 0, lp); time.sleep(0.2); u.PostMessageW(h, 0x201, 1, lp); time.sleep(0.15); u.PostMessageW(h, 0x202, 0, lp); time.sleep(1); continue
    if s.startswith('dump'):
        open(os.path.join(G, 'hudfix.dump'), 'w').close(); time.sleep(1); continue
    if s.startswith('hold:'):
        _, k, sec = s.split(':'); post(k); time.sleep(float(sec)); post(k, False); time.sleep(0.5); continue
    post(s); time.sleep(0.12); post(s, False); time.sleep(1.0)
print('alive' if p.poll() is None else 'exit %x' % (p.poll() & 0xffffffff))
if p.poll() is None: p.kill()
