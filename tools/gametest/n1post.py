# NFS1: start focused, then send keys to the game window with PostMessage (no global input) and grab its window.
# Usage: python n1post.py step... ; steps: key names (enter, esc, up, down, left, right), wN, s:name
import subprocess, time, sys, ctypes, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ui
u = ctypes.windll.user32
G = r'D:\Games\NFS\NFS1SE'
VK = {'enter': 0x0D, 'esc': 0x1B, 'up': 0x26, 'down': 0x28, 'left': 0x25, 'right': 0x27, 'space': 0x20}
p = subprocess.Popen([G + r'\NFS_WIN.EXE'], cwd=G); t = time.time(); w = None
while time.time() - t < 10 and not w:
    w = [x for x in ui.find_wins(p.pid) if x[2].startswith('NFS SE')]; time.sleep(0.05)
u.SwitchToThisWindow(w[0][0], True); h = w[0][0]
time.sleep(15)
D = os.path.dirname(os.path.abspath(__file__))
for s in sys.argv[1:]:
    if p.poll() is not None: print('DIED', hex(p.poll() & 0xffffffff), 'before', s); break
    if s.startswith('w'): time.sleep(float(s[1:])); continue
    if s.startswith('s:'):
        if u.GetForegroundWindow() == h: ui.shot(os.path.join(D, s[2:] + '.png'), ui.find_wins(p.pid)[0][3])
        else: print('not foreground, no shot')
        continue
    vk = VK[s]; sc = ui.SC[s]; ext = (1 << 24) if s in ui.EXT else 0
    u.PostMessageW(h, 0x100, vk, 1 | (sc << 16) | ext); time.sleep(0.12)
    u.PostMessageW(h, 0x101, vk, 1 | (sc << 16) | ext | (3 << 30)); time.sleep(1.0)
print('alive' if p.poll() is None else 'exit %x' % (p.poll() & 0xffffffff))
if p.poll() is None: p.kill()
