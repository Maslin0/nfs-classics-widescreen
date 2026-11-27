Need for Speed III: Hot Pursuit — 16:9 и геймпад
=================================================

Запуск: nfs3.exe (диск не нужен, установка не нужна).

Что установлено:
  * NFS3 Modern Patch 1.6.1 (VEG, veg.by) — запуск на Windows 10/11, настоящий широкий экран:
    1920x1080, 3D шире (угол обзора "Automatic"), HUD у краёв без растяжения, меню паузы
    на весь экран без растяжения. Подробности — readme_en.txt / readme_ru.txt.
  * Рендер nGlide (nfs3.ini: ThrashDriver=nglide). В drivers\nglide\thrash.ini включено
    NGLIDE_RESOLUTION=1 и NGLIDE_ASPECT=1: экран всегда в разрешении рабочего стола,
    главное меню (640x480) показывается 4:3 по центру с чёрными полями, без растяжения.
  * Мой рендер legendfix (drivers\legendfix, nfs3.ini: ThrashDriver=legendfix) — прослойка над
    nGlide: в меню внизу подсказка кнопок геймпада «A Select  B Back», как в консольных версиях.
    Убрать — пустой файл legendfix.off рядом с nfs3.exe или ThrashDriver=nglide в nfs3.ini.
  * Xidi 5 (dinput.dll + Xidi.32.dll + Xidi.ini) — геймпад XInput виден игре как джойстик,
    курки работают как газ/тормоз.
  * SilentPatch NFS90s (winmm.dll = ASI Loader, SilentPatchNFS90s.asi) — в том числе исправляет
    опрос джойстика через Xidi (без него машина сама рулила и ехала на старте).
  * Вступительные ролики отключены (NoMovies=1 в nfs3.ini).

Геймпад:
  левый стик — руль             RT — газ, LT — тормоз (аналоговые)
  RB / LB — передача вверх/вниз X — ручник
  Y — взгляд назад              Back — камера
  LS — сигнал / сирена          RS — фары
  A — выбор (Enter), B / Start — назад / пауза (Esc), крестовина — меню

  В игре (Options > Controllers) должно стоять: Steer — Joystick 1 Axis X,
  Accelerate/Brake — Joystick 1 Axis Y, Handbrake — Button A, Camera — Button B,
  Shift up/down — Button C/D, Horn — Button E, Lights — Button H. Если раскладку
  сбросили — кнопка "Reset to Defaults" возвращает именно её.

Прочее:
  * Разрешение и графика — Options > Graphics (по умолчанию 1920x1080x32).
  * Если глючат фары ночью — Advanced Settings > Headlights: Vertex.
  * Другие рендеры — dgvoodoo, dx7, dx8 (nfs3.ini, ThrashDriver=...).
  * Дополнительные машины с диска-раздачи (official add-ons cars) — самораспаковывающиеся
    архивы, их нужно распаковать в эту папку (не устанавливались).
