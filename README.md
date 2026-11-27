# NFS classics: true 16:9 + gamepad

Fixes and setups for **The Need for Speed SE, NFS II SE, NFS III: Hot Pursuit, NFS: High Stakes and
NFS: Porsche Unleashed** (PC, Windows 10/11):

* real widescreen: wider 3D view (Hor+), no stretching, HUD at the screen edges, menus in their original 4:3
  shape with black bars;
* resolution follows the monitor;
* XInput gamepad (Xbox; DualShock/DualSense through DS4Windows, Steam Input, …): left stick steers,
  RT/LT gas/brake, RB/LB gears;
* game-breaking bugs on modern Windows fixed (see each part below).

The repository holds **my own code and configuration only**. Game files are not included (you need the
original discs), and the third-party patches are linked, not copied.

Русская версия — ниже.

## What is in here

| Part | My code | Third-party parts used |
|---|---|---|
| NFS1 SE | `nfs1se/src/nfs1fix.c` → `IFORCE.DLL` (the game's force-feedback DLL, replaced): Windows 10 start-up fixes, no-CD, copy-protection fix (stuck in 1st gear), Hor+ widescreen with the HUD and cockpit split to the edges, XInput gamepad with a button legend in the menus, sound (`nfs.cfg`) and the music-streaming crash, clean exit. `dplay.c` → `DPLAY.dll` stub. | [dgVoodoo2](http://dege.freeweb.hu/dgVoodoo2/dgVoodoo2.html) (`DDraw.dll`, tested with file version 4.7.1.3000) |
| NFS2 SE | `nfs2se/src/hudfix.c` → `Drivers\hudfix\hudfix.dll`: Thrash renderer proxy that un-stretches the 2D (HUD to the edges, continuous top bar, 4:3 menus, centred pause menu with full-width stripes) and shows the button legend (`legend.h`) in the menus' black bar | [Verok's NFS2SE patch 1.05](https://verokster.blogspot.com/2019/11/need-for-speed-ii-second-edition-patch.html) ([mirror](https://community.pcgamingwiki.com/files/file/2448-need-for-speed-ii-second-edition-patch-by-verok-verokster-105/)), [SilentPatch NFS90s](https://github.com/CookiePLMonster/SilentPatchNFS90s), [Xidi 5](https://github.com/samuelgr/Xidi) |
| NFS3 | `nfs3/src/legendfix.c` → `drivers\legendfix\legendfix.dll`: Thrash proxy over nGlide that draws a console-style "(A) Select (B) Back" legend in the menus (texture made with GDI, uploaded and drawn through the game's own Thrash calls) | [NFS3 Modern Patch 1.6.1 (VEG)](https://veg.by/en/projects/nfs3/), [nGlide](https://www.zeus-software.com/downloads/nglide/) (bundled with it), SilentPatch NFS90s, Xidi 5 |
| NFS4 | `nfs4/src/legendfix.c` → `drivers\legendfix\legendfix.dll`: the same legend proxy over the Vulkan driver | [NFS4 Modern Patch 0.1.0 (VEG)](https://veg.by/en/projects/nfs4/), [NFS4 Vulkan Thrash driver (UltraJericho, ModDB)](https://www.moddb.com/games/need-for-speed-high-stakes/downloads/nfs4-vulkan), SilentPatch NFS90s, Xidi 5 |
| NFS5 | `nfs5/src/cdsfix.c` → `cdsfix.asi`: 16-bit "Bad display mode" fix, display-mode list that always contains the desktop mode, profile resolution fix, force-feedback crash fix (game bug at race start with a bound joystick). `nfs5/src/wsfix.c` → `Drivers\wsfix\wsfix.dll`: Thrash proxy that pillarboxes the 640x480 menus. `nfs5/src/padnav.c` → `padnav.asi`: console-style pad control of the menus (d-pad jumps between the buttons that wsfix finds in the drawn frame, A presses, B back, X/Start RACE, Y options, Start pauses the race) and A/B/X/Y badges on the bottom bar. `setpad.py`: resets a profile's pad bindings. | Verok's NFS5 patch 1.06 ([gamepressure](https://www.gamepressure.com/download/need-for-speed-porsche-unleashed-veroks-patch-v106-mod/za14cb0)), SilentPatch NFS90s, Xidi 5 |

Each part's `game/` folder holds my configuration files (and, after building, my DLLs) laid out like the
game folder; `game/README_*.txt` describes the setup in detail (in Russian).

## Building

Visual Studio 2017+ or Build Tools with "Desktop development with C++" (x86 tools). Run `build_all.bat`; the
DLLs land in `<part>\game\`. The NFS3/NFS4 `legendfix` proxy is generated from the real driver's export list
(`gen.py`, Python + pefile): copy `src` into the game folder as `_patch` and run its `build.bat` there.

## Installing (easy way)

1. Download `nfs-classics-widescreen.zip` from [Releases](../../releases/latest) and unpack it next to your
   disc images (the folder that holds the images, or their sub-folders, e.g. `Games\NFS3\NFS3HP.cue`).
2. Double-click `install.bat`, choose a part (1–5, several, or A = all).

The installer finds the disc (a mounted drive, or an `.iso` / `.bin`+`.cue` / `.mdf`+`.mds` image — BIN and
MDF are converted to a temporary ISO and mounted by Windows itself), copies the game data, downloads the
third-party patches from their official pages, puts in exactly the files that were tested (each one is
checked by MD5, see `installer/manifest.json`), adds my files and makes a desktop shortcut. Default folder:
`C:\Games\NFS\<part>`.

Two archives cannot be downloaded by a script (the sites need a browser): **Verok's NFS2 SE patch**
(PCGamingWiki) and the **NFS4 Vulkan driver** (ModDB). The installer opens their page; download the file
there and press Enter — it is picked up from your Downloads folder. 7z archives are unpacked with
an installed 7-Zip, or with `7zr.exe` downloaded from 7-zip.org.

The release zip holds only the installer, my configuration and my built DLLs — no game or third-party files.

## Installing by hand

1. Copy the game data from the original disc (folders listed in the part's README).
2. Install the third-party patches for that part (table above).
3. Copy the contents of `<part>\game\` over the game folder.

`tools/pack/`: `mkmanifest.py` writes the installer manifest from a working install, `mkrelease.py` builds
the release zip, `build.py` makes all-in-one patch archives for private use (they contain third-party files
and are not published).

## Tools

* `tools/testaids/` — test helpers: GL frame capture (`glshot`), fake XInput pad (`fakepad`), DirectInput /
  WinMM read logger with crash dump (`dispy`), hardware watchpoints (`watch`).
* `tools/gametest/` — scripts that drive a game through its own window messages and capture frames.

---

## По-русски

Патчи и настройки для NFS1 SE, NFS2 SE, NFS3, NFS4 и NFS5 под Windows 10/11:

* настоящий широкий экран: 3D шире (Hor+), без растяжения, HUD у краёв, меню в 4:3 с чёрными полями;
* разрешение — по монитору;
* геймпад XInput: левый стик — руль, RT/LT — газ/тормоз, RB/LB — передачи;
* исправлены вылеты и поломки на современных системах (подробно — в `<часть>/game/README_*.txt`).

В репозитории только мой код и мои настройки. Файлы игр не прилагаются (нужен оригинальный диск),
сторонние патчи — по ссылкам в таблице выше.

**Установка:**

1. Скачайте `nfs-classics-widescreen.zip` из [Releases](../../releases/latest) и распакуйте рядом с
   образами дисков (в папку с образами или в папку, где лежат папки с образами).
2. Дважды щёлкните `install.bat` и выберите часть (1–5, несколько через запятую или A — все).

Установщик сам найдёт образ (.iso, .bin/.cue, .mdf/.mds), скопирует игру, скачает сторонние патчи с
официальных страниц, проверит каждый файл и сделает ярлык на рабочем столе. Два архива скрипт скачать
не может — патч Verok для NFS2 SE (PCGamingWiki) и Vulkan-драйвер для NFS4 (ModDB): установщик откроет
страницу в браузере, скачайте файл и нажмите Enter — он найдётся в папке «Загрузки».

Сборка из исходников: Visual Studio / Build Tools с C++, запустить `build_all.bat`.

## License

My code and configuration: MIT (see `LICENSE`). Third-party patches keep their own licenses; the games
belong to Electronic Arts.
