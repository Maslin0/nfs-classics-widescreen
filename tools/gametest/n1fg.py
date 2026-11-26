# Start NFS1 and focus its window as soon as it appears (like a normal launch); report crash / alive after N s.
import subprocess, time, sys, ctypes, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ui
u = ctypes.windll.user32
G = r'D:\Games\NFS\NFS1SE'; N = float(sys.argv[1]) if len(sys.argv) > 1 else 40
p = subprocess.Popen([G + r'\NFS_WIN.EXE'], cwd=G); t = time.time()
while time.time() - t < 10:
    w = [x for x in ui.find_wins(p.pid) if x[2].startswith('NFS SE')]
    if w: u.SwitchToThisWindow(w[0][0], True); print('focused at', round(time.time() - t, 2)); break
    time.sleep(0.05)
while time.time() - t < N:
    time.sleep(0.5)
    if p.poll() is not None: print('exit', hex(p.poll() & 0xffffffff), 'at', round(time.time() - t, 1)); break
else: print('alive', N, 's'); p.kill()
