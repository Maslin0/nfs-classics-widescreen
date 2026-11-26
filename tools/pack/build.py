# Builds one zip per part: patch\ (files that are new or changed compared with the original disc),
# install.bat (copies the needed disc files, then the patch) and README.txt.
# Usage: python -I build.py <out_dir>
import os, sys, hashlib, zipfile, fnmatch

GAMES = r'D:\Games\NFS'
DISC = r'D:\Games\NFS\_work\disc'
OUT = sys.argv[1]
PARTS = {
    'NFS1SE': ('The Need for Speed SE', 'NFS_WIN.EXE', 'README_nfs1fix.txt'),
    'NFS2SE': ('Need for Speed II SE', 'nfs2se.exe', 'README_16x9_gamepad.txt'),
    'NFS3': ('Need for Speed III: Hot Pursuit', 'nfs3.exe', 'README_16x9_gamepad.txt'),
    'NFS4': ('Need for Speed: High Stakes', 'nfs4.exe', 'README_16x9_gamepad.txt'),
    'NFS5': ('Need for Speed: Porsche Unleashed', 'nfs5.exe', 'README_16x9_gamepad.txt'),
}
# never shipped: logs, test output, the player's own saves/replays/progress, backups
SKIP = ['*.log', '*.orig', '*.bak', '*.bmp', 'glshot*', 'fakepad*', 'dispy*', 'wsfix.dump', 'wsfix.off', 'hudfix.off',
        'replay.*', 'gamedata\\replay\\*', 'gamedata\\tmptrk\\*', 'fe_out.txt', 'nfs1fix.debug', 'shot.req',
        'savedata\\db\\*', 'savedata\\carspecs\\*', 'savedata\\ghost.gst', 'savedata\\saves\\*',
        'savedata\\*.sav', 'savedata\\player.lst', 'savedata\\pic16.fsh', 'savedata\\nfs5.trk', 'savedata\\*.hud',
        'fedata\\stats\\carspecs\\player*.spc', 'gamedata\\savegame\\*', 'gamedata\\config\\paths.dat']

HEAD = '''{title} — патч 16:9 + геймпад
==================================================

Нужен оригинальный диск игры (образ). Патч берёт с диска только данные игры
({take}), всё остальное — в папке patch.

Установка:
  1. Подключите образ диска. ISO открывается двойным щелчком в Windows 10/11.
     BIN/CUE и MDF/MDS — через WinCDEmu или Daemon Tools, либо распакуйте образ 7-Zip в папку.
  2. Распакуйте этот архив в любую папку и запустите install.bat.
  3. Укажите букву диска с игрой (например E:\\) или папку с распакованным образом,
     затем папку установки (Enter — C:\\Games\\NFS\\{part}).
  4. Запуск: {exe} в папке установки. Диск больше не нужен.

Если install.bat не подходит: скопируйте с диска {take} в пустую папку,
поверх скопируйте содержимое папки patch и снимите с файлов атрибут «Только чтение».

Геймпад: любой XInput (Xbox; DualShock/DualSense — через DS4Windows, Steam и т.п.).
Исходники моих исправлений лежат в patch\\_patch.

------------------------------------------------------------------------------
Подробности (как это было настроено):

'''

def walk(root):
    files, dirs = {}, set()
    for dp, dn, fn in os.walk(root):
        rel = os.path.relpath(dp, root)
        if rel.lower().startswith('_patch'): continue
        if rel != '.' and not dn and not fn: dirs.add(rel)
        for f in fn:
            full = os.path.join(dp, f); files[os.path.relpath(full, root)] = full
    return files, dirs

def md5(p):
    m = hashlib.md5()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''): m.update(b)
    return m.hexdigest()

def skipped(rel):
    r = rel.lower()
    return any(fnmatch.fnmatch(r, s) or fnmatch.fnmatch(os.path.basename(r), s) for s in SKIP)

os.makedirs(OUT, exist_ok=True)
for part, (title, exe, readme) in PARTS.items():
    inst, disc = os.path.join(GAMES, part), os.path.join(DISC, part)
    I, empty = walk(inst)
    D = {k.lower(): v for k, v in walk(disc)[0].items()}
    top_disc = {n.lower(): n for n in os.listdir(disc)}
    # disc entries the install was made from: top-level names present in both
    patch, same = [], set()
    for rel, full in sorted(I.items()):
        d = D.get(rel.lower())
        if d is not None and os.path.getsize(d) == os.path.getsize(full) and md5(d) == md5(full): same.add(rel.split(os.sep)[0].lower()); continue
        if not skipped(rel): patch.append((rel, full))
    # disc entries the install was made from: top-level names with at least one file still identical to the disc
    take = sorted(top_disc[n] for n in same)
    # source code of my own fixes goes along (folder _patch)
    src = []
    for dp, dn, fn in os.walk(os.path.join(inst, '_patch')):
        for f in fn:
            if f.lower().endswith(('.c', '.h', '.def', '.bat', '.py')):
                full = os.path.join(dp, f); src.append(('_patch\\' + os.path.relpath(full, os.path.join(inst, '_patch')), full))
    dirs_needed = sorted(empty)
    bat = ['@echo off', 'chcp 65001 >nul', 'setlocal',
           'rem %s: copies the game files from the original disc and applies the 16:9 + gamepad patch.' % title,
           'set "SRC=%~1"', 'set "DST=%~2"',
           'if "%SRC%"=="" set /p "SRC=Path to the ' + part + ' disc (mounted drive letter like E:\\ or an unpacked folder): "',
           'if "%DST%"=="" set "DST=C:\\Games\\NFS\\' + part + '"',
           'set /p "ANS=Install to %DST% ? (Enter = yes, or type another folder): "',
           'if not "%ANS%"=="" set "DST=%ANS%"',
           'if not exist "%SRC%\\' + take[0] + '" (echo Not the ' + part + ' disc: %SRC%\\' + take[0] + ' not found & pause & exit /b 1)',
           'mkdir "%DST%" 2>nul']
    for t in take:
        if os.path.isdir(os.path.join(disc, t)):
            bat.append('robocopy "%%SRC%%\\%s" "%%DST%%\\%s" /E /NFL /NDL /NJH /NJS /NP >nul' % (t, t))
        else:
            bat.append('copy /Y "%%SRC%%\\%s" "%%DST%%\\" >nul' % t)
    bat += ['robocopy "%~dp0patch" "%DST%" /E /NFL /NDL /NJH /NJS /NP >nul',
            'attrib -R "%DST%\\*" /S /D >nul']
    for d in dirs_needed: bat.append('mkdir "%%DST%%\\%s" 2>nul' % d)
    # NFS1: the disc's copy-protection marker (with it, a writable install loses engine power)
    if part == 'NFS1SE': bat.append('del /F /Q "%DST%\\SIMDATA\\CARSPECS\\BY_R&T" 2>nul')
    bat += ['echo.', 'echo Done. Start: %%DST%%\\%s' % exe, 'echo Read: %%DST%%\\%s' % readme, 'pause']
    zp = os.path.join(OUT, '%s_16x9_gamepad.zip' % part)
    with zipfile.ZipFile(zp, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for rel, full in patch: z.write(full, 'patch\\' + rel)
        for rel, full in src: z.write(full, 'patch\\' + rel)
        z.writestr('install.bat', '\r\n'.join(bat) + '\r\n')
        head = HEAD.format(title=title, part=part, exe=exe, take=', '.join(take))
        z.writestr('README.txt', (head + open(os.path.join(inst, readme), encoding='utf-8').read()).replace('\r\n', '\n').replace('\n', '\r\n').encode('utf-8-sig'))
    print(part, 'disc:', take, '| patch files:', len(patch), '| empty dirs:', len(dirs_needed), '|', os.path.getsize(zp) // 1024, 'KB')
