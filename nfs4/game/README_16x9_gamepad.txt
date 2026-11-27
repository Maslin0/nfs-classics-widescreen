Need for Speed: High Stakes (NFS4) — 16:9 и геймпад
===================================================

Запуск: nfs4.exe (диск не нужен, установка не нужна).

Что установлено:
  * NFS4 Modern Patch 0.1.0 (VEG, veg.by) — nfs4.exe на основе версии 4.50, настройки в nfs4.ini,
    без реестра. Подробности — readme_en.txt / readme_ru.txt.
  * Vulkan Thrash Driver (UltraJericho, ModDB, версия 2026.10.15) — drivers\vulkan,
    nfs4.ini: ThrashDriver=vulkan. Даёт настоящий широкий экран в гонке: угол обзора по
    соотношению сторон (Hor+), HUD у краёв без растяжения, меню в высоком разрешении 4:3
    по центру, FPS без ограничения 64 без изменения физики.
    Настройки — drivers\vulkan\vulkan.ini (WindowMode = 3 — полноэкранное окно;
    4 — эксклюзивный полный экран; FrontEndStretch=0 — меню без растяжения).
  * Мой рендер legendfix (drivers\legendfix, nfs4.ini: ThrashDriver=legendfix) — прослойка над
    Vulkan-драйвером: в меню внизу подсказка кнопок геймпада «A Select  B Back», как в консольных
    версиях. Убрать — пустой файл legendfix.off рядом с nfs4.exe или ThrashDriver=vulkan в nfs4.ini.
  * В игре: Options > Graphics — Screen Size 1920x1080x32 (если монитор другой — выберите его
    разрешение), Wide Screen = Off
    (это старый режим "с полосами", широкий экран теперь делает драйвер).
  * SilentPatch NFS90s (winmm.dll = ASI Loader, SilentPatchNFS90s.asi) — исправляет опрос
    джойстика через Xidi (без него машина сама рулила и ехала на старте), Alt+F4 и др.
  * Xidi 5 (dinput.dll + Xidi.32.dll + Xidi.ini) — геймпад XInput виден игре как джойстик,
    курки работают как газ/тормоз.
  * Вступительные ролики отключены (NoMovies=1 в nfs4.ini).

Геймпад:
  левый стик — руль             RT — газ, LT — тормоз/задний ход (аналоговые)
  RB / LB — передача вверх/вниз X — ручник
  Y — взгляд назад              Back — камера
  LS — сигнал / сирена          RS — фары
  A — выбор (Enter), B / Start — назад / пауза (Esc), крестовина — меню

  В игре (Options > Controllers) стоит раскладка по умолчанию: руль — Joystick 1 Axis X,
  газ/тормоз — Joystick 1 Axis Y, Handbrake — Button A, Camera — Button B,
  Shift up/down — Button C/D, Horn — Button E, Lights — Button H.
  Если раскладку сбросили — кнопка "Reset To Defaults" возвращает именно её.
  Важно: игра запоминает раскладку джойстика, только если геймпад подключён при запуске.

Если что-то не так:
  * нет Vulkan / чёрный экран — в nfs4.ini ThrashDriver=dx7 (без широкого экрана и подсказок);
  * дополнительные машины (official add-ons cars) — самораспаковывающиеся архивы,
    не устанавливались.
