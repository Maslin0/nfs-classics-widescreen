# NFS5 menu test with the fake pad (fakepad.asi reads fakepad.txt): steps are button names or s:shot / wN.
import subprocess, time, sys, ctypes, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ui
u = ctypes.windll.user32
G = r'D:\Games\NFS\NFS5'; D = os.path.dirname(os.path.abspath(__file__))
B = {'up': 0x1, 'down': 0x2, 'left': 0x4, 'right': 0x8, 'start': 0x10, 'back': 0x20, 'a': 0x1000, 'b': 0x2000, 'x': 0x4000, 'y': 0x8000}
def pad(b): open(os.path.join(G, 'fakepad.txt'), 'w').write('0 0 0 %x\n' % b)
pad(0)
p = subprocess.Popen([G + r'\nfs5.exe'], cwd=G); t = time.time(); w = None
while time.time() - t < 30 and not w: w = [x for x in ui.find_wins(p.pid) if x[2]]; time.sleep(0.2)
u.SwitchToThisWindow(w[0][0], True); time.sleep(25)
def shot(name):
    from PIL import Image
    open(os.path.join(G, 'glshot.req'), 'w').close(); time.sleep(2)
    try: Image.open(os.path.join(G, 'glshot.bmp')).resize((640, 360)).save(os.path.join(D, name + '.png')); os.remove(os.path.join(G, 'glshot.bmp'))
    except Exception as e: print('noshot', name, e)
for s in sys.argv[1:]:
    if p.poll() is not None: print('DIED', hex(p.poll() & 0xffffffff)); break
    h0 = [x for x in ui.find_wins(p.pid) if x[2]][0][0]
    if u.GetForegroundWindow() != h0: u.SwitchToThisWindow(h0, True); time.sleep(1); print('refocus')
    if s.startswith('s:'): shot(s[2:]); continue
    if s.startswith('c:'):
        open(os.path.join(G, 'padnav.cmd'), 'w').write(s[2:].replace(',', ' ').replace(';', chr(10)) + chr(10))
        while os.path.exists(os.path.join(G, 'padnav.cmd')): time.sleep(0.2)
        time.sleep(0.5); continue
    if s == 'dump': open(os.path.join(G, 'wsfix.dump'), 'w').close(); time.sleep(1.5); continue
    if s.startswith('w'): time.sleep(float(s[1:])); continue
    pad(B[s]); time.sleep(0.15); pad(0); time.sleep(0.9)
print('alive' if p.poll() is None else 'exit %x' % (p.poll() & 0xffffffff))
if p.poll() is None: p.kill()
pad(0)
