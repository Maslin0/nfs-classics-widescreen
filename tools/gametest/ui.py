# Window lookup, screen grabs and scancode key input for the game tests.
import ctypes, time
from ctypes import wintypes
u = ctypes.windll.user32
u.SetProcessDPIAware()


def find_wins(pid=None):
    res = []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, wintypes.HWND, wintypes.LPARAM)
    def cb(h, l):
        if u.IsWindowVisible(h):
            p = wintypes.DWORD(); u.GetWindowThreadProcessId(h, ctypes.byref(p))
            n = ctypes.create_unicode_buffer(256); u.GetWindowTextW(h, n, 256)
            r = wintypes.RECT(); u.GetWindowRect(h, ctypes.byref(r))
            if pid is None or p.value == pid:
                res.append((h, p.value, n.value, (r.left, r.top, r.right, r.bottom)))
        return True
    u.EnumWindows(cb, 0)
    return res


def shot(path, rect=None):
    from PIL import ImageGrab
    ImageGrab.grab(bbox=rect, all_screens=True).save(path)


SC = {'enter': 0x1C, 'esc': 0x01, 'up': 0x48, 'down': 0x50, 'left': 0x4B, 'right': 0x4D, 'space': 0x39,
      'f1': 0x3B, 'f2': 0x3C, 'f3': 0x3D, 'f4': 0x3E, 'f5': 0x3F, 'f6': 0x40, 'tab': 0x0F, 'bksp': 0x0E,
      'pgup': 0x49, 'pgdn': 0x51, 'home': 0x47, 'end': 0x4F}
for ch in 'abcdefghijklmnopqrstuvwxyz':
    SC.setdefault(ch, {'q': 0x10, 'w': 0x11, 'e': 0x12, 'r': 0x13, 't': 0x14, 'y': 0x15, 'u': 0x16, 'i': 0x17, 'o': 0x18,
                       'p': 0x19, 'a': 0x1E, 's': 0x1F, 'd': 0x20, 'f': 0x21, 'g': 0x22, 'h': 0x23, 'j': 0x24, 'k': 0x25,
                       'l': 0x26, 'z': 0x2C, 'x': 0x2D, 'c': 0x2E, 'v': 0x2F, 'b': 0x30, 'n': 0x31, 'm': 0x32}[ch])
EXT = {'up', 'down', 'left', 'right', 'pgup', 'pgdn', 'home', 'end'}


class KI(ctypes.Structure):
    _fields_ = [('wVk', wintypes.WORD), ('wScan', wintypes.WORD), ('dwFlags', wintypes.DWORD),
                ('time', wintypes.DWORD), ('dwExtraInfo', ctypes.c_size_t)]


class INP(ctypes.Structure):
    _fields_ = [('type', wintypes.DWORD), ('ki', KI), ('pad', ctypes.c_byte * 8)]


def keydown(name, up=False):
    fl = 0x8 | (0x1 if name in EXT else 0) | (0x2 if up else 0)
    i = INP(1, KI(0, SC[name], fl, 0, 0)); u.SendInput(1, ctypes.byref(i), ctypes.sizeof(i))


def key(name, hold=0.1):
    keydown(name); time.sleep(hold); keydown(name, True)
