# Snapshot writable memory of a process's main image (+ optional heap ranges) as int32 arrays; diff snapshots.
import ctypes, struct, sys
from ctypes import wintypes as W
k = ctypes.windll.kernel32
k.OpenProcess.restype = W.HANDLE
k.VirtualQueryEx.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t]; k.VirtualQueryEx.restype = ctypes.c_size_t
k.ReadProcessMemory.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]
class MBI(ctypes.Structure):
    _fields_ = [('BaseAddress', ctypes.c_void_p), ('AllocationBase', ctypes.c_void_p), ('AllocationProtect', W.DWORD),
                ('PartitionId', W.WORD), ('RegionSize', ctypes.c_size_t), ('State', W.DWORD), ('Protect', W.DWORD), ('Type', W.DWORD)]
def open_proc(pid): return k.OpenProcess(0x0410, False, pid)
def regions(h, lo=0x400000, hi=0x7fff0000, image_only=True):
    a = lo; out = []
    while a < hi:
        m = MBI()
        if not k.VirtualQueryEx(h, ctypes.c_void_p(a), ctypes.byref(m), ctypes.sizeof(m)): break
        base = m.BaseAddress or 0
        if m.State == 0x1000 and m.Protect in (0x04, 0x40) and (not image_only or m.Type == 0x1000000) and m.RegionSize < 64 << 20:
            out.append((base, m.RegionSize))
        a = base + m.RegionSize
    return out
def snap(h, regs):
    s = {}
    for b, n in regs:
        buf = ctypes.create_string_buffer(n); r = ctypes.c_size_t()
        if k.ReadProcessMemory(h, ctypes.c_void_p(b), buf, n, ctypes.byref(r)): s[b] = buf.raw[:r.value]
    return s
