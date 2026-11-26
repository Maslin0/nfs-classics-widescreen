# Block until the user has not touched mouse/keyboard for N seconds (default 60).
import ctypes, time, sys
class L(ctypes.Structure): _fields_ = [('cbSize', ctypes.c_uint), ('dwTime', ctypes.c_uint)]
need = float(sys.argv[1]) if len(sys.argv) > 1 else 60
t0 = time.time()
while True:
    l = L(); l.cbSize = 8; ctypes.windll.user32.GetLastInputInfo(ctypes.byref(l))
    idle = (ctypes.windll.kernel32.GetTickCount() - l.dwTime) / 1000
    if idle >= need: print('idle', idle, 'after', int(time.time() - t0), 's'); break
    time.sleep(5)
