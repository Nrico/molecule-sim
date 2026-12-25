<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/hero-dark.svg">
  <img src="images/hero-light.svg" alt="Molecule Sim: a one-inch board with a molecule floating above its screen">
</picture>

# Molecule Sim

Molecules fold, membranes assemble, bacteria hunt and waves turn into spirals, all on the LOLIN S3 Mini Pro. There are no words and nothing to set up. The board tours eleven simulations by itself, and you can tilt or shake it to interfere.

### [Open the installer](https://nrico.github.io/molecule-sim/)

It puts Molecule Sim on your board from Chrome or Edge on a computer. There's nothing else to install.

## The scenes

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/scenes-dark.svg">
  <img src="images/scenes-light.svg" alt="Eleven line drawings, one for each scene: molecule, membrane, droplets, channel, ratchet, zipper, lattice, microtubules, chemotaxis, Turing and waves">
</picture>

These are real simulations and not recordings, so no two runs are the same. On the board they look like this:

![Eleven screens from the simulation, in the same order](images/screens.png)

[What happens in each scene, and what the colors mean](TECHNICAL.md#scenes)

## The board

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/board-dark.svg">
  <img src="images/board-light.svg" alt="The board with labels. Left button: tap for autopilot, hold for the next scene. Middle button: start the scene again. Right button: pause. Tilting pushes things and shaking adds heat.">
</picture>

Everything is built in, so there's nothing to wire. The maker has a page with [specs and pins](https://www.wemos.cc/en/latest/s3/s3_mini_pro.html), a [schematic](https://www.wemos.cc/en/latest/_static/files/sch_s3_mini_pro_v1.0.0.pdf) and [dimensions](https://www.wemos.cc/en/latest/_static/files/dim_s3_mini_pro_v1.0.0.pdf).

> [!NOTE]
> The board is sold with more than one kind of screen, and they look alike. The kind Molecule Sim was made on is recognized and starts by itself. On any other, the first start shows test cards: press any button on the board while the card has **no red edge**. Only the first kind has been tried on a real board, so if none of the cards looks right, please open an issue.

| Seller | Screen |
|---|---|
| [LOLIN on AliExpress](https://www.aliexpress.com/item/3256807173247391.html), the maker's own "Buy it" link | Ask before ordering |
| [Bits4Bots on Tindie](https://www.tindie.com/products/bits4bots/s3-mini-pro-v100-lolin-wifi-bluetooth-iot/) | Listed as GC9A01 when checked in December 2026 |
| [HiTechChain](https://hitechchain.se/en/startsida/s3-mini-pro-v100-lolin-wifi-bluetooth-iot-board-based-esp32-s3fh4r2-tft-imu), Sweden | Listed as GC9A01 when checked in December 2026 |

## Put it on your board

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/steps-dark.svg">
  <img src="images/steps-light.svg" alt="Four steps: plug in the board, press Install, choose the board in the list, watch">
</picture>

1. Plug the board into your computer with a USB-C cable that carries data.
2. [Open the installer](https://nrico.github.io/molecule-sim/) in Chrome or Edge and press **Install**.
3. Choose **USB JTAG/serial debug unit** in the browser's list and press **Connect**.
4. Watch the cable on the page fill up. The board restarts and the tour begins. If it shows a test card first, press any button on the board while the card has no red edge.

Installing replaces whatever is on the board now. The page checks that it's the right kind of board first, and asks before replacing anything it doesn't recognize. Nothing is sent anywhere: it all happens between your browser and the board.

| If this happens | Do this |
|---|---|
| The board isn't in the list | Try another cable. Then unplug the board, hold the **left button** while you plug it back in, let go and press Install again. |
| "Another program is using the board" | Close any serial monitor or other tab that's connected to it. |
| The install stopped partway | Press Try again. An unfinished install can't harm the board. |
| The screen stays dark | Unplug the board and plug it back in. |
| You picked the wrong test card, or the screen is black or scrambled | The wrong screen was chosen. Hold the **right button** while you plug the board in, then press any button when the card has no red edge. |

## How it works

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/inside-dark.svg">
  <img src="images/inside-light.svg" alt="Core 0 runs the physics and passes a finished snapshot to core 1, which draws it and reads the buttons and tilt">
</picture>

The chip has two cores and each one has a single job, so a slow calculation never tears the picture. It runs at about 33 frames a second and stays cool, at 32 to 34 °C, because the clock is held at 80 MHz for most scenes. [More about the code](TECHNICAL.md#code-layout)

## Build it yourself

With [PlatformIO](https://platformio.org/install/cli) and the board plugged in:

```bash
pio run -e molecule -t upload
```

The scenes also run on a Mac, which makes it quick to try changes. [Tuning on the Mac](TECHNICAL.md#tuning-on-the-mac)

| Folder | What's in it |
|---|---|
| `src/` | The firmware, one file per scene |
| `tools/` | The Mac test bench and a screen grabber |
| `installer/` | The installer page's source. `python3 installer/build.py --compile` repacks it |
| `docs/` | The finished page, served by GitHub Pages |
| `images/` | These pictures. `python3 images/build.py` redraws them |

## License

[MIT](LICENSE). Other people's open-source work is listed in [THIRD-PARTY.md](THIRD-PARTY.md). This is a hobby project and isn't connected with WEMOS or LOLIN.
