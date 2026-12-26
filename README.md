<div align="center">

# ttype

**A minimal, solo, Monkeytype-inspired terminal typing trainer written in pure C11.**

Zero servers. Zero bloat. Zero external UI dependencies. Transparent background. **Huge 28pt Monkeytype-sized words right inside your terminal.**

![C11](https://img.shields.io/badge/C11-pure%20stdlib-e2b714?style=flat-square)
![Dependencies](https://img.shields.io/badge/dependencies-none-9ece6a?style=flat-square)
![Offline](https://img.shields.io/badge/mode-100%25%20offline-7aa2f7?style=flat-square)
![Terminal](https://img.shields.io/badge/terminal-Kitty%20auto--zoom-bb9af7?style=flat-square)

<br>

<img src="docs/typing.png" alt="ttype 3-line typing viewport at 28pt" width="90%" />

</div>

---

## Install

Install `ttype` and `ttype-big` in **one command** and run `ttype` from **any directory**:

```bash
curl -fsSL https://raw.githubusercontent.com/mniaap/ttype/main/install.sh | sh
```

Requires `git`, `gcc`, and `make`. Installs to `~/.local/bin/` (override with `PREFIX=/path`). If `~/.local/bin` isn't in your `PATH`, the script prints the line to add to your shell config.

<details>
<summary><b>Build from source manually</b></summary>

```bash
git clone https://github.com/mniaap/ttype.git
cd ttype
make
make install
```
</details>

---

## Why `ttype`?

- **Instant startup** — tiny C11 binary (~77 KB), compiles in under a second with `-Wall -Wextra -Werror`.
- **Native transparency** — every theme leaves your terminal background untouched (`bg = ""`), blending into dark, light, or blurred translucent terminals.
- **Monkeytype geometry** — strict, centered **3-line rolling viewport** with automatic **28pt same-terminal zoom** in Kitty (restored cleanly on exit).
- **Zero-shift caret** — no inserted `│` glyphs pushing letters sideways while you type.
- **Offline & private** — config, history, personal bests, weak-key stats, and PB ghost curves live as plain text under `~/.config/ttype/` and `~/.local/share/ttype/`.

---

## Feature Showcase

### Post-Test Analytics & Dual-Series Chart
After every run, `ttype` shows your **Net WPM**, **Accuracy**, **Raw WPM**, **Consistency**, and character breakdown (`correct/incorrect/extra/missed`) with a dual-series chart plotting cumulative **WPM** (`█`) against momentary **Raw WPM** (`•`), plus your slowest bigrams and weakest keys.

<p align="center">
  <img src="docs/results.png" alt="ttype results screen with dual-series WPM chart" width="88%" />
</p>

Press **`w`** to drill your weakest individual keys or **`b`** to launch a targeted **25-word drill built from your slowest bigrams**.

### Searchable Command Line (`Esc`)
Press **`Esc`** at any time to live-filter every setting—modes, themes, caret styles, typed effects, tape mode, pace caret, punctuation, numbers, line width, and Zen mode—without memorizing shortcuts.

<p align="center">
  <img src="docs/palette.png" alt="ttype searchable command palette" width="82%" />
</p>

---

## Features at a Glance

### Modes & Modifiers
| Mode / Toggle | Details |
| :--- | :--- |
| **Time** | `15`, `30`, `60`, or `120` seconds with live countdown & progress line |
| **Words** | `10`, `25`, `50`, or `100` words |
| **Quote** | Curated prose quotes for longer rhythm practice |
| **Code** | Built-in snippets for `c`, `py`, `js`, `rs`, and `sh` |
| **Weak-key drill (`w`)** | Generates text weighted toward keys you miss most often |
| **Bigram drill (`b`)** | Targets the 2-letter pairs where you slowed down or slipped |
| **Custom file (`--file`)** | Practice typing any local text file |
| **Punctuation & Numbers** | Toggle `@punct` and `#nums` in `time` / `words` tests |
| **Error modes** | `free-flow` (with `Ctrl+W` word delete) or `strict` (stop-on-error) |

### Display & Focus
- **Kitty Auto-Zoom (28pt):** Automatically zooms the current Kitty window to **28pt** and restores your default font size on exit. Override with `TTYPE_FONT_SIZE=24 ttype` or disable with `TTYPE_FONT_SIZE=0 ttype`.
- **Other Terminals:** Run `ttype-big` to open a dedicated zoomed window in `ghostty`, `foot`, `alacritty`, or `wezterm`.
- **Responsive Layout & `SIGWINCH`:** Automatically adapts spacing, header, palette, results, and history to compact zoomed windows and cleanly redraws on resize.
- **Subtle Flashes:** Finished words briefly pulse in bold accent (~180 ms); typos flash the caret in error color (~140 ms).
- **Typed Effects:** `keep`, `fade`, `hide`, or `dots`.
- **Caret Styles:** `bar` (zero-shift bold underline), `block`, or `underline`.
- **Tape Mode:** `off`, `letter`, or `word` (single horizontal scrolling line).
- **Pace Caret & PB Ghost Replay:** Saves per-second character progress in `ghosts.csv` on every new PB so `pace caret: pb` replays your *actual* pacing curve (or pick `avg`, `last`, or a fixed WPM).
- **Zen Mode (`--zen`):** Hides the header, timer, progress bar, live WPM, and footer until you finish or hit `Esc`.
- **7 Transparent Themes:** `terminal` *(default)*, `serika`, `tokyo-night`, `catppuccin`, `gruvbox`, `rose-pine`, and `monochrome`.

---

## Usage & CLI Options

```bash
ttype                          # launch with saved config
ttype --mode words --words 25  # quick 25-word run
ttype --mode code --lang c     # practice C snippets
ttype --file notes.txt         # practice a custom file
ttype --zen --punct --nums     # focus mode with punctuation & numbers
```

| Flag | Values / Effect |
| :--- | :--- |
| `--mode <m>` | `time`, `words`, `quote`, `code`, `weak` |
| `--time <s>` | `15`, `30`, `60`, `120` |
| `--words <n>` | `10`, `25`, `50`, `100` |
| `--lang <l>` | `c`, `py`, `js`, `rs`, `sh` |
| `--file <path>` | Practice typing your own text file |
| `--theme <name>` | `terminal`, `serika`, `tokyo-night`, `catppuccin`, `gruvbox`, `rose-pine`, `monochrome` |
| `--tape <mode>` | `off`, `letter`, `word` |
| `--typed <effect>` | `keep`, `fade`, `hide`, `dots` |
| `--pace <target>` | `off`, `pb`, `avg`, `last`, or numeric WPM |
| `--width <32-110>` | Fixed focus column width (`0` = auto ~78% of terminal) |
| `--punct` / `--nums` | Mix punctuation or numbers into `time` / `words` tests |
| `--zen` | Focus mode (hide header, timer, progress bar, WPM, footer) |
| `--strict` / `--free` | Stop-on-error vs. free-flow error handling |
| `--help` | Print CLI usage |

---

## Keyboard Shortcuts

| Key | Action |
| :--- | :--- |
| `Esc` | Open searchable command palette |
| `Tab` | Instant restart |
| `Ctrl+W` | Delete previous word |
| `Ctrl+T` | Cycle color theme |
| `Ctrl+H` | Open progress, sparkline & personal bests (when idle) |
| `b` | Launch slowest-bigram drill *(on results screen)* |
| `w` | Launch weak-key drill *(on results screen)* |
| `Ctrl+Q` / `Ctrl+C` | Quit cleanly (restores terminal state & Kitty font size) |

---

## Local Data & Config

| File | Purpose |
| :--- | :--- |
| `~/.config/ttype/config.conf` | Saved preferences (theme, mode, caret, effects, width, zen) |
| `~/.local/share/ttype/history.csv` | Completed test history & personal bests per mode |
| `~/.local/share/ttype/ghosts.csv` | Per-second PB position curves for ghost pace replay |
| `~/.local/share/ttype/weak.dat` | Cumulative missed-character counts for weak-key drills |

---

## Uninstall

Remove `ttype` and `ttype-big` (keeps your saved stats and config):

```bash
curl -fsSL https://raw.githubusercontent.com/mniaap/ttype/main/uninstall.sh | sh
```

To also delete `~/.config/ttype/` and `~/.local/share/ttype/`:

```bash
curl -fsSL https://raw.githubusercontent.com/mniaap/ttype/main/uninstall.sh | sh -s -- --purge
```

---

## Project Structure

```text
ttype/
├── main.c        # CLI parsing, poll() loop, SIGWINCH, command palette
├── engine.c/h    # Text generation, free/strict state, metrics, bigrams
├── tui.c/h       # Raw termios, Kitty zoom, 3-line renderer, charts, history UI
├── stats.c/h     # CSV history, PB lookup, ghost curve replay, weak-key profile
├── config.c/h    # XDG config loading & persistence
├── themes.c/h    # 7 transparent ANSI/truecolor themes
├── words.h       # Word lists, quotes, and code snippets
├── ttype-big     # Dedicated-window launcher for other terminals
├── install.sh    # One-command installer
├── uninstall.sh  # One-command uninstaller (--purge optional)
├── Makefile      # Clean -Wall -Wextra -Werror build
└── docs/         # README screenshots
```

---

<div align="center">

Built for fast fingers, quiet terminals, and clean C.

</div>
