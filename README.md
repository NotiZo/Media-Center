# Media Center on the MCB1700

COE718 Embedded Systems Design final project (Toronto Metropolitan University, Fall 2026)
by Raymond Cao Jiang.

A media center for the Keil MCB1700 board (NXP LPC1768, ARM Cortex-M3), written in C with
no operating system. A joystick-driven main menu leads to four modes:

| Mode | What it does |
| --- | --- |
| Photo Gallery | Steps through four pictures with LEFT / RIGHT, looping at each end |
| MP3 Player | The board appears to the PC as a USB speaker; the potentiometer sets the volume |
| Stacker | Arcade timing game: stop the sliding row to build a tower 12 rows high |
| Bomberman | Drop bombs to break bricks and defeat three enemies that dodge their own blasts |

Sound effects (menu ticks, jingles, a recorded explosion) play on the board's speaker in
the background.

## Hardware

- Keil MCB1700 evaluation board (LPC1768)
- ULINK2 / ULINK-ME debugger
- Two USB cables: one for the debugger, one to the board's USB device port (MP3 mode only)

| Board part | Used for |
| --- | --- |
| 320 x 240 LCD (SPI) | All graphics |
| Joystick | Navigation and game controls |
| INT0 button (P2.10) | Return to the main menu from any mode |
| Potentiometer (P0.25, ADC) | MP3 volume |
| DAC (P0.26) + speaker | MP3 audio and sound effects |
| USB device port | Audio from the PC |
| Timer 0 / Timer 1 | 32 kHz MP3 audio / 8 kHz sound effects |
| 8 LEDs | Stacker height, Bomberman lives |

## Controls

| Where | Control | Action |
| --- | --- | --- |
| Menu | UP / DOWN | Move the cursor |
| Menu | SELECT | Open the highlighted mode |
| Gallery | LEFT / RIGHT | Previous / next photo |
| MP3 | Potentiometer | Volume |
| Stacker | SELECT | Drop the row |
| Bomberman | Joystick / SELECT | Move / drop a bomb |
| Anywhere | INT0 | Back to the main menu |

## Building and running

1. Open the project file (`.uvprojx`) in **Keil uVision 5**.
2. Check **Options for Target -> Linker**: the scatter file must be `DMA.sct`.
3. Build (F7). Expected result: 0 errors, about 405 KB of the 512 KB flash used.
4. Connect the ULINK, then load (F8). If Keil freezes on load, try another lab computer
   (see Troubleshooting).
5. For MP3 mode, also connect the board's USB device port to the PC and play any audio.

**Do not add these files to the Keil source groups.** They are `#include`d by other files,
and adding them causes "multiply defined" errors:
`img1.c`-`img4.c`, `menu_bg.c`, `spr_*.c`, `snd_explosion.c`.

## Code layout

| File | Contents |
| --- | --- |
| `main.c` | Main menu and the state machine (MENU, GALLERY, MP3, GAME, BOMBER) |
| `common.c/.h` | Shared helpers: joystick edge detection, INT0 check, delay, title bar |
| `gallery.c/.h` | Photo gallery |
| `mp3.c/.h` | USB speaker mode (based on the Keil USBAudio example) |
| `sound.c/.h` | Sound effects on Timer 1 |
| `game.c/.h` | Stacker |
| `bomber.c/.h` | Bomberman map, bombs, player and game loop |
| `bomber_enemy.c` | Bomberman enemy AI (danger map + breadth-first search) |
| `bomber_shared.h` | Constants and data shared by the two Bomberman files |
| `usb*.c/.h`, `adcuser.c` | Keil USB audio files (`usbhw.c` modified, see below) |
| `DMA.sct` | Linker scatter file placing the USB buffer in USB RAM |
| `img*.c`, `menu_bg.c`, `spr_*.c` | Images as RGB565 C arrays (GIMP / Piskel) |
| `snd_explosion.c` | 8-bit, 8 kHz explosion sound |
| `Font_16x24_h.h` | Courier-style LCD font (from FreeMono Bold) |

Every mode follows the same pattern: set up, loop until INT0, clean up, return to the menu.

## Changes to the Keil USB example

- `usbhw.c`: `USB_IRQHandler` now clears `FRAME_INT` and `ERR_INT`. Without this the USB
  interrupt fires endlessly and the MP3 mode can't exit.
- `DMA.sct`: the USB RAM rule is `* (USB_RAM)` instead of `usbhw.o (USB_RAM)`, so the DMA
  buffer still lands in USB RAM if Keil renames the object file.
- The example's older `LPC17xx.h` is used, because the USB files use its register names.

## Troubleshooting

- **No sound in MP3 mode:** in VMware, connect the board under
  Virtual Machine -> Removable Devices, then check Windows lists "NXP LPC17xx" as a speaker.
- **Keil freezes on Load or Settings:** the debugger link on that computer is stuck.
  Try another station; in Options -> Debug -> Settings, a working one shows `0x2BA01477`.
- **Images upside down:** `GLCD_Bitmap()` draws the last row first, so images are drawn
  one row at a time.

## Credits

- Keil (ARM Ltd.), USB Audio Device example for LPC17xx
- TinyWorlds, "Explosion" sound, OpenGameArt.org (CC0)
- GNU FreeFont, FreeMono Bold (GPL with font exception)
