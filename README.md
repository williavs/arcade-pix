# arcade-pix

Three classic games — **Pong, Snake, and Tetris** — on a single 8×32 WS2812 LED matrix,
driven by an **ESP32-C3** and **two rotary encoders**. No WiFi, no host, no app. One file of
plain Arduino C++. Plug it into 5V and play.

Double-press either encoder to cycle games.

---

## Games & controls

Hold the panel **landscape** (32 wide) for Pong/Snake, **portrait** (32 tall) for Tetris.

| Game | Layout | Controls |
|------|--------|----------|
| **Pong** | landscape | Each encoder = one paddle (turn to slide). Ball starts slow and **accelerates every volley**. Anti-aliased so it glides between pixels. |
| **Snake** | landscape | Encoder A — turn to steer left/right. **Wraps through walls**; dies only on itself. Starts slow, **speeds up as it grows**. |
| **Tetris** | portrait (8 wide × 32 tall) | Encoder A turn = move L/R · A click = rotate · B click = hard drop. Line clears + top-out restart. |

**Switch game:** rapid **double-press** either encoder → Pong → Snake → Tetris → Pong.

---

## Hardware

| Part | Notes |
|------|-------|
| ESP32-C3 SuperMini | Any ESP32-C3 board works; avoid strap pins 2/8/9 |
| 8×32 WS2812B matrix | BTF-LIGHTING "ECO" flex (an Adafruit PID 2294 clone) — **column-zigzag** wiring |
| 2× KY-040 rotary encoder | with push-button |
| 5V supply | USB is fine — games light < ~30 px at low brightness |

A diffuser over the panel hides the pixel grid and looks great, but isn't required.

---

## Wiring

| Matrix | → C3 | | Encoder A | → C3 | | Encoder B | → C3 |
|---|---|---|---|---|---|---|---|
| V+ | 5V | | + | 3V3 | | + | 3V3 |
| V- | GND | | GND | GND | | GND | GND |
| DIN | GPIO5 | | CLK | GPIO0 | | CLK | GPIO4 |
| | | | DT | GPIO1 | | DT | GPIO6 |
| | | | SW | GPIO3 | | SW | GPIO7 |

Both encoders share the single 3V3 pad (they draw almost nothing). The panel's `OUT` pad is unused.

**Panel mapping:** this matrix is **column-zigzag** (not row-serpentine). The `xy()` function handles it:

```cpp
uint16_t xy(int x, int y) {            // x = 0..31 (long), y = 0..7 (short)
  return (x & 1) ? x * 8 + (7 - y) : x * 8 + y;
}
```

If your panel renders vertically mirrored, swap the `(7 - y)` / `y` halves. Different panel? This is
the one function to change.

---

## Build & flash

Uses [PlatformIO](https://platformio.org/):

```bash
pio run -e arcade-pix -t upload
```

The pins, board, and libraries are all set in `platformio.ini`.

> **Reflashing note:** the constant full-panel refresh disables interrupts long enough to block the
> C3's USB auto-reset, so re-uploads usually need the board put into download mode by hand:
> unplug → hold **BOOT** → plug in USB → release BOOT, then upload.

---

## Extending

Each game is a `*Step()` function called from `loop()` via a tiny dispatcher (`G_PONG/G_SNAKE/G_TETRIS`).
Add a game = write a `void myGameStep()` + an init, then add it to `gameInit()`/`gameStep()` and bump
`G_COUNT`. Tuning knobs live at the top of each game (speeds, paddle size, gate constants, colors).

---

## License

MIT — see [LICENSE](LICENSE).
