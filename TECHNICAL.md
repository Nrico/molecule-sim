# How Molecule Sim works

The short version is in the [README](README.md). This is the long one: every scene, the serial commands, tuning and the code layout.

Eleven wordless little biophysics worlds on a 0.85" screen. An autopilot tours them one
after another and inside each one turns the knobs (temperature, stickiness, voltage,
food, feed rate) so every change of state happens on its own. Colour, size, sparks,
clamps, shudders, blinking bonds and trails show what is going on instead of text. Every
so often the camera zooms in on the interesting part.

## Hardware (nothing to wire)

Everything is on the board. The pins are in `src/board_config.h`:

| Part | Pins |
|---|---|
| 0.85" 128×128 LCD (SPI) | SCLK 40, MOSI 38, CS 35, DC 36, RST 34, backlight 33 (HIGH = on). Offsets X 2 / Y 1, MADCTL 0xC8, inversion on, frame rotated 180° in software |
| QMI8658C IMU (I2C) | SDA 12, SCL 11, address 0x6A/0x6B |
| Buttons (active low) | IO0, IO47, IO48 |
| WS2812 RGB LED | data IO8, power-enable IO7 (driven HIGH) |

## Software setup

PlatformIO (CLI or VS Code). The pioarduino platform in `platformio.ini` brings the
ESP32 Arduino core 3.x. No external libraries are needed: the display driver
(`src/display.h`) talks to the panel with ESP-IDF SPI + DMA, the IMU uses `Wire`, and the
LED uses the core's `rgbLedWrite`.

## Flashing

1. Plug the board in over USB-C. It shows up as `/dev/cu.usbmodem*`.
2. Check the display first:
   ```bash
   pio run -e testpattern -t upload
   ```
   Expected: red square top-left, green top-right, blue bottom-left, white bottom-right,
   magenta 1-px border on all four edges, yellow arrow pointing up, bars
   white/yellow/cyan/green/magenta/red/blue, cyan strip in the bottom 4 rows.
3. Flash the sim:
   ```bash
   pio run -e molecule -t upload
   ```
4. Watch the debug line:
   ```bash
   pio device monitor
   ```
If the upload can't find the board, hold IO0, tap RESET, release IO0, and upload again.

In the `molecule` build, holding IO47 while the board boots shows the test pattern for 3 s.

## Controls

| Input | Effect |
|---|---|
| IO0 tap | Toggle the autopilot. When it is off, the cyan gauge track glows teal, the scene holds its knobs, tilt drives it directly, and the tour stops |
| IO0 hold (0.6 s) | Next scene |
| IO47 | Restart the current scene |
| IO48 | Pause. The gauge strip and LED breathe |
| Tilt (x) | The scene's signed drive (voltage, flow, tug...). Measured relative to how the board is resting, so a desk tilt doesn't bias it |
| Shake | A heat burst that fades over a few seconds (in *waves*, a hard shake is a defibrillator shock) |

The tour order is the table below. After a switch the screen fades in from black and a row
of dots along the bottom shows which scene you are on.

## Scenes

The gauge strip along the bottom is always heat (orange), stickiness or supply (yellow), and
the signed drive (cyan, from the centre). The background goes navy when cold and maroon when hot.

| # | Scene | What happens | Cues |
|---|---|---|---|
| 0 | molecule | A 14-bead chain folds, melts and refolds; 12 ions pair, repel and flow under a voltage | See below |
| 1 | membrane | 60 lipids (head + two tail beads) scatter, clump into droplets, then zip into bilayer sheets; heat tears them | Lilac loose, amber droplet, teal sheet with a shimmer; a clamp ring and zoom when a sheet forms |
| 2 | droplets | Sticky particles condense into liquid droplets (phase separation) that merge, then dissolve when heated | Droplet skins glow; sparks on merge, nucleation and split |
| 3 | channel | K+ leaks out through a gated pore until the voltage balances it (resting potential); a Na+ stimulus flips it and a pump restores it | Blue/red charge tint on each side, green/red gate flaps that shudder and clamp, field chevrons, a spinning pump wheel |
| 4 | ratchet | Walkers on a flashing sawtooth track move one way from random kicks (a Brownian ratchet); no ATP stops them; a load stalls them | Footprints, cargo on a stalk, load arrows |
| 5 | zipper | A DNA double strand melts from GC-poor patches and re-zips; a helicase ring unzips it by force | Rungs blink, then snap with sparks; the helicase ring pushes along |
| 6 | lattice | An HP protein on a grid anneals into a water-hiding core, holds, melts and refolds (Monte Carlo) | Orange H and blue P residues, blinking H-H contacts, a core glow and clamp ring on folding |
| 7 | microtubules | Twelve filaments grow from a centrosome using a shared tubulin pool; they lose their GTP cap and collapse (catastrophe) or recover (rescue); cold melts them all | Bright cap at the tip, red peeling "ram's horns" and red sparks on collapse, a green ring on rescue, faint dots for free tubulin |
| 8 | chemotaxis | 36 run-and-tumble bacteria find a food blob using only a short memory of the smell; the blob moves, then disappears | Teal = getting better, coral = worse; tumbling cells flash white with splayed flagella; trails; an amber implosion when the swarm arrives |
| 9 | turing | Gray-Scott reaction-diffusion drifts through recipes: dividing spots, maze, coral, holes, spots | White rings where new seeds land; tilt raises the feed on one side |
| 10 | waves | Excitable tissue (Barkley model): a pacemaker sends planar waves, one is cut and curls into a spiral (re-entry), then a shock wipes it out | Amber pacemaker strip, violet cut line, white flash on the shock, the LED throbs red while spiralling |

### Molecule (scene 0) in detail


- **Background:** navy when cold, maroon when hot.
- **Voltage:** faint dashes drift along the field. Electrode strips show red on the + side and blue on the − side, brighter with stronger voltage.
- **Chain:** coral when loose, amber in between, teal when folded. Contacts show as blinking pale-yellow links, brighter when stickiness is higher.
- **Fold:** a white ring clamps down with 4 ticks, the chain shudders and flashes white, and yellow sparks burst out (heat released).
- **Unfold:** the beads swell, and blue sparks rush in (heat absorbed).
- **Ions:** red (+) and blue (−), with fading trails.
  - A bonded ± pair gets a blinking link and halo. A white spark marks it forming, and a grey puff marks it breaking.
  - Like charges that get too close turn violet and show a fading ring.
  - An ion crossing an edge makes a yellow burst and flashes the LED yellow.
- **Camera:** about every 26 s, and whenever the chain folds, the view zooms 2.2× onto the protein for about 6 s. It follows the chain, shows the beads as glossy balls with thick bonds, then pulls back out. The voltage frame and gauges stay fixed on screen.
- **Gauge strip (bottom 4 rows):** heat (orange), stickiness (yellow), and voltage (cyan, growing from the centre toward the sign of E).
- **LED:** follows the chain colour, flashes yellow on each crossing, and breathes white when paused.

Autopilot loop for this scene:

| Phase | kT | eps | E | Advances when |
|---|---|---|---|---|
| Fold | 1.5 | 12 | 0.4 | FOLDED held 4 s, or 30 s |
| Unfold | ramps +0.35/s, max 7 | 2 | 0 | UNFOLDED held 4 s, or 30 s |
| Flow | 2.2 | 5 | ±3, sign flips at 7 s | 14 s |
| Freeze | 0.25 | 11 | 0 | 9 s |

## Serial

At 115200 baud, one line per second: the scene's own state, then frame rate, physics time
and die temperature.

```
[waves] phase=spiral excited=0.308 iter=10 tilt=+0.00 fps=33 phys=14.6ms temp=34C
```

Commands:

- `scene N`: go to scene N; `next`: the next one
- `auto`: toggle the autopilot
- `reset`, `pause`
- `shake`: inject heat
- `zoom`: start a close-up now
- `phase N`: jump to a phase of the current scene
- `dump`: framebuffer as hex, for `tools/capture.py`
- `info`: IMU address, tilt, heat, free heap, CPU clock, temperature

Capture screens to PNG (pairs of command and name, plus seconds to wait):

```bash
python3 tools/capture.py /dev/cu.usbmodem1101 shots "scene 9" turing 20 "scene 10" waves 25
```

## Tuning on the Mac

Every scene builds on a Mac too, so physics can be tuned without flashing:

```bash
tools/host/build.sh
tools/host/run 9 2000 200 out        # scene 9, 2000 frames, save a frame every 200 to out/
python3 tools/host/montage.py out.png out 10
```

`run` prints each scene's debug line once per simulated second. Extra arguments script
input (`zoom@N`, `shake@N`, `phase=K@N`, `tilt=X@N`, `manual@N`), and `SEED=n` in the
environment makes runs repeatable. `tools/host/sweep.sh` rebuilds with `-D` overrides to
compare parameter values side by side.

## Code layout

| File | Core | Role |
|---|---|---|
| `src/main.cpp` | both | Physics task pinned to core 0 (one frame every 30 ms), render loop on core 1, scene switching, tour, per-scene CPU clock, serial |
| `src/scene.h`, `src/scenes.cpp` | | The scene interface (reset, step, publish, enter, draw, debug) and the tour order |
| `src/scenes/*.cpp` | 0 + 1 | One file per scene (molecule is split into physics, autopilot and draw). Physics and autopilot run on core 0; draw runs on core 1 from a published snapshot |
| `src/scenes/cells.h` | 0 | Periodic neighbour grid for the particle scenes |
| `src/scenes/fieldview.h` | 1 | 64×62 field grids drawn smooth at 2× through the camera |
| `src/sim.*` | 0 | Platform-free helpers: RNG, exp and Gauss lookup tables, controls, event ring, the shared arena for field scenes |
| `src/gfx.*` | 1 | Framebuffer drawing, sparks, zooming camera, gauges, LED, test pattern, scene dots |
| `src/input.*` | 1 | Buttons, IMU tilt (relative to rest) and shake heat |
| `src/display.h` | 1 | Panel init and double-buffered SPI DMA |
| `tools/host/` | Mac | The tuning harness |

Physics publishes each frame into a snapshot under a lock and notifies the render loop.
One-off events (fold, catastrophe, crossing...) travel through a lock-free
single-producer, single-consumer ring.

## Heat and speed

The CPU runs at 80 MHz by default (`CPU_MHZ` in `main.cpp`), which keeps the chip cool. The
three heaviest scenes (membrane, Turing, waves) ask for 160 MHz while they are on screen
(the `mhz` field of their `Scene`), and the clock drops back when the tour moves on. On
the board everything runs at 33 fps (chemotaxis about 28), at 32–34 °C.

Physics hot loops and drawing primitives are marked `HOT` (placed in internal RAM). With
both cores fetching code from flash, the render core kept evicting the physics loop from
the shared cache, and that alone made the membrane scene about 70% slower. If a scene ever
runs over its 30 ms budget, the physics task still yields, so the sim just slows down
instead of tripping the watchdog.
