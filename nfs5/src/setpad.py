# Resets the gamepad bindings of an NFS5 player profile to the game's default joystick layout (which Xidi.ini
# is built around). Only needed for a profile whose controls were changed in Options > Controllers.
# Binding record after "Controller.<Action>\0": 6 dwords = type (1 axis, 2 button, 3 key), device (0 = keyboard,
# 1 = joystick 1), axis/button/scancode, direction (+1/-1 for axes), 0, char.
# Usage (game closed): python _patch\setpad.py savedata\<number><name>.sav
import struct, sys
M = 0xFFFFFFFF  # -1
B = {'Accel': [1, 1, 1, M, 0, 0], 'Brake': [1, 1, 1, 1, 0, 0], 'SteerLeft': [1, 1, 0, M, 0, 0], 'SteerRight': [1, 1, 0, 1, 0, 0],
     'HandBrake': [2, 1, 0, 0, 0, 0], 'LookBehind': [2, 1, 2, 0, 0, 0], 'ResetCar': [2, 1, 3, 0, 0, 0], 'CameraView': [2, 1, 5, 0, 0, 0],
     'ShiftUp': [3, 0, 30, 0, 0, 97], 'ShiftDown': [3, 0, 44, 0, 0, 122], 'Horn': [3, 0, 35, 0, 0, 104], 'Lights': [3, 0, 38, 0, 0, 108]}
for f in sys.argv[1:]:
    d = bytearray(open(f, 'rb').read())
    for k, v in B.items():
        key = b'Controller.' + k.encode() + b'\x00'; i = d.find(key)
        if i < 0: print(f, 'no', k); continue
        struct.pack_into('<6I', d, i + len(key), *v)
    open(f, 'wb').write(d); print(f, 'ok')
