# Generates GAMEDATA\CONFIG\PATHS.DAT (19 x 80-byte path slots) for the folder this script lives in.
import os, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
slots = ['gamedata/config/','gamedata/savegame/','frontend/speech/','simdata/soundbnk/','frontend/music/',
         'frontend/art/','gamedata/modem/','frontend/movie/','gamedata/replay/','simdata/misc/',
         'simdata/etrackfm/','simdata/ntrackfm/','simdata/slides/','simdata/carfams/','simdata/soundbnk/',
         'simdata/carspecs/','simdata/dash/','simdata/misc/','frontend/show/']
out = b''
for s in slots:
    p = (os.path.join(root, s.replace('/', os.sep))).encode('ascii')
    assert len(p) < 80, p
    out += p + b'\0' * (80 - len(p))
assert len(out) == 0x5f0
open(os.path.join(root, 'GAMEDATA', 'CONFIG', 'PATHS.DAT'), 'wb').write(out)
print('written for', root)
