# RLVM-NX v1.0

Порт интерпретатора визуальных новелл **RealLive** (`rlvm`) для **Nintendo Switch**, by **Xaster**.

Запускайте классику VisualArts/Key прямо с консоли: **CLANNAD**, **Kanon**, **Air**, **SNOW**, **Planetarian**, **Little Busters!**, **Tomoyo After**, **Kud Wafter** и другие игры на движке RealLive — включая версии с русификаторами и патчами на базе **rlBabel**.

> ⚠️ Игра не входит в поставку. Нужны оригинальные файлы вашей копии игры (папка с `SEEN.TXT`). RLVM-NX — это эмулятор/интерпретатор, а не сборник игр.

---

## 🇷🇺 Русский

### Что нового в этой сборке

**🎵 Звук**
- Исправленное воспроизведение музыки и голосов: декодеры `.nwa` и `.ovk` починены, пропадания треков и зависания при смене BGM устранены.
- Корректная работа SE, фоновой музыки и голосовых архивов (KOE/NWK/OVK).

**🖼️ Графика**
- Аддитивный свет и эффекты (`composite=1`) рендерятся как задумано — без чёрных прямоугольников и потерянной альфы.
- Правильные маски и логотипы (например, логотип KEY в CLANNAD больше не заливается чёрным).
- Шейдерный рендер, плавные переходы и прозрачные окна выбора без тёмных подложек под строками меню.

**🎛️ Консольный лаунчер**
- Три режима вида библиотеки игр: сетка, карусель и список — с плавной анимацией прокрутки.
- Автоподхват обложек для каждой игры; поддерживаются любые файлы `.ico` (включая `CLANNAD_FV.ICO`).
- Редактируемые настройки: акцентный цвет, режим вида, стартовый экран, сброс статистики.

**🔤 Настройка шрифтов**
- Отдельное подменю Font Settings с **живым превью**: жирность, масштаб, ширина букв и межстрочный интервал.
- Поддержка системного шрифта Switch (автоизвлечение через `pl`), кастомные шрифты из папки `FONTS/`.

**📖 Ридер прохождений**
- Встроенный просмотр `.txt`-гайдов по кнопке **R3**: плавная прокрутка, скроллбар, сенсорное управление.
- Поиск по тексту гайда (клавиша **Y** — экранная клавиатура Switch, **X** — следующий результат), автоопределение кодировки CP1251 → UTF-8.

**⏱️ Трекер времени игры**
- RLVM-NX записывает время игры для каждой новеллы (монотонно, только при аккуратном выходе **− +**).
- Общее и по-игровое время отображаются в лаунчере.

### Установка

1. Создайте на microSD папку `sdmc:/switch/rlvm/` и поместите туда `RLVM-NX.nro`.
2. Рядом с NRO создайте папки:
   - `sdmc:/switch/rlvm/games/<ИмяИгры>/` — папка игры целиком (файлы оригинальной версии, русификатор rlBabel при наличии — внутрь папки игры).
   - `sdmc:/switch/rlvm/FONTS/` — свои шрифты (`.ttf`/`.ttc`), если хотите заменить системный.
   - `sdmc:/switch/rlvm/COVERS/` — обложки игр (`.png`/`.jpg`/`.ico` с именем папки игры).
   - `sdmc:/switch/rlvm/GUIDES/` — текстовые гайды (`.txt`) для встроенного ридера.
3. Сейвы каждой игры хранятся отдельно в `SAVES/<папка игры>/` — прогресс одной новеллы не мешает другой.

> 💡 **Совет для тяжёлых игр:** запускайте большие новеллы (CLANNAD, Little Busters! и т.п.) через **Title Override** — удерживайте кнопку **R** при запуске любой игры в меню HOME. Это даст процессу полный объём оперативной памяти и сильно ускорит загрузку.

### Управление

| Кнопка | Действие |
|---|---|
| **A** | Дальше по тексту / подтвердить выбор (ускоряет строку до конца) |
| **B** | Назад / закрыть меню |
| **ZR** | Быстрый прогон (fast-forward) |
| **L3** / **ZL** | Скрыть / показать окно текста |
| **R3** | Открыть встроенный ридер прохождений |
| **−** + **+** | Аккуратный выход в лаунчер (сохраняет время игры и глобальный прогресс) |

В лаунчере: стики/D-pad — навигация, **A** — запуск игры, **X** — настройки (шестерёнка), **+** — выход.

### Сборка из исходников

Нужен [devkitPro](https://devkitpro.org/) (devkitA64 + инструменты). В папке `build-nx/` уже настроена CMake-сборка под Switch:

```bash
export PATH=/c/devkitPro/devkitA64/bin:/c/devkitPro/tools/bin:/c/devkitPro/msys2/usr/bin:$PATH
make -C build-nx -j4
```

Готовый бинарь — `build-nx/RLVM-NX.nro`. Исходный десктопный `rlvm` (Linux/macOS) собирается прежним способом через scons — см. `STATUS.TXT`.

### Лицензия и благодарности

RLVM-NX основан на свободном проекте [rlvm](https://github.com/eglaysher/rlvm) (Elliot Glaysher и сообщество, © 2006–…), распространяется под лицензией **GNU GPL v3**. Порт для Nintendo Switch и все улучшения оболочки — by **Xaster**, версия **1.0**.

---

## 🇬🇧 English

**RLVM-NX v1.0** is a port of the RealLive visual novel interpreter (`rlvm`) to the **Nintendo Switch**, by **Xaster**. Play VisualArts/Key classics — CLANNAD, Kanon, Air, SNOW, Planetarian, Little Busters!, Tomoyo After, Kud Wafter and other RealLive titles — including fan translations built on **rlBabel**.

> ⚠️ Games are not included. You need the original files of your own copy (the folder containing `SEEN.TXT`). RLVM-NX is an interpreter, not a game bundle.

### Highlights of this build

- **🎵 Fixed audio** — `.nwa`/`.ovk` decoding repaired, no more vanished tracks or hangs on BGM changes; SE, music and voice archives (KOE/NWK/OVK) work correctly.
- **🖼️ Fixed graphics** — additive glow (`composite=1`) renders properly, masks and logos (e.g. the KEY logo in CLANNAD) keep their alpha, shader-based rendering, and selection windows are transparent without dark boxes under each choice line.
- **🎛️ Console launcher** — three library view modes (grid, carousel, list) with smooth scrolling, automatic cover art for every game (any `.ico` file supported), accent color and startup screen settings.
- **🔤 Font tuning** — a dedicated Font Settings submenu with live preview (bold, scale, glyph width, spacing), Switch system font extraction and custom fonts from `FONTS/`.
- **📖 Walkthrough reader** — built-in `.txt` guide viewer on **R3** with smooth scrolling, scrollbar, touch support, text search (**Y** opens the Switch keyboard, **X** jumps to the next match), and CP1251 → UTF-8 auto-detection.
- **⏱️ Playtime tracking** — per-game playtime recorded on graceful exit (**− +**) and shown in the launcher.

### Installation

1. Create `sdmc:/switch/rlvm/` on your microSD and put `RLVM-NX.nro` there.
2. Next to the NRO create:
   - `sdmc:/switch/rlvm/games/<GameName>/` — the full game folder (original release files; put the rlBabel patch inside the game folder if you use one).
   - `sdmc:/switch/rlvm/FONTS/` — your own fonts (`.ttf`/`.ttc`) to override the system font.
   - `sdmc:/switch/rlvm/COVERS/` — cover art (`.png`/`.jpg`/`.ico` named after the game folder).
   - `sdmc:/switch/rlvm/GUIDES/` — `.txt` walkthroughs for the built-in reader.
3. Saves are stored per game in `SAVES/<game folder>/`, so progress stays separate for each title.

> 💡 **Tip for heavy games:** launch big titles (CLANNAD, Little Busters!, …) via **Title Override** — hold **R** while starting any game from the HOME menu. This grants the process the full RAM budget and makes loading noticeably faster.

### Controls

| Button | Action |
|---|---|
| **A** | Advance text / confirm choice (finishes the current line) |
| **B** | Back / close menu |
| **ZR** | Fast-forward |
| **L3** / **ZL** | Hide / show the text window |
| **R3** | Open the built-in walkthrough reader |
| **−** + **+** | Graceful exit to the launcher (saves playtime and global progress) |

In the launcher: sticks/D-pad navigate, **A** launches a game, **X** opens settings, **+** exits.

### Building from source

Requires [devkitPro](https://devkitpro.org/) (devkitA64 + tools). The Switch CMake build is preconfigured in `build-nx/`:

```bash
export PATH=/c/devkitPro/devkitA64/bin:/c/devkitPro/tools/bin:/c/devkitPro/msys2/usr/bin:$PATH
make -C build-nx -j4
```

The resulting binary is `build-nx/RLVM-NX.nro`. The original desktop `rlvm` (Linux/macOS) still builds with scons — see `STATUS.TXT`.

### License & credits

RLVM-NX is based on the free software project [rlvm](https://github.com/eglaysher/rlvm) (Elliot Glaysher and contributors, © 2006–…), released under the **GNU GPL v3**. The Nintendo Switch port and all shell improvements are by **Xaster**, version **1.0**.
