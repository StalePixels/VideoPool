# Video Pool

Video Pool, written by James Hutchby for OCP in 1984, on the ZX Spectrum Next. It is the same game with a new engine: the table, the balls and the menus have up to 256 colours, the balls are hardware sprites, and everything moves at 50 pictures a second. It is made with [SPO/OGE](https://github.com/StalePixels/SPOOGE).

It plays your own copy of the original. The balls, the texts, the rules' tables, the letters and the intro come from that file, and the game does nothing without it.

<img src="docs/screenshots/break.png" width="320" height="256" alt="The balls of a break roll apart on the green table"> <img src="docs/screenshots/aim.png" width="320" height="256" alt="The mark is above the table, and the power grows"> <img src="docs/screenshots/title.png" width="320" height="256" alt="The intro: a pencil has signed below the big word POOL">

## Get the game

The game is on SPUN, the Next's package manager: [Video Pool Enhancer](https://spun.nextbestnetwork.com/catalogue/mprgyh). On a Next with SPUN:

```
.spun get mprgyh
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/mprgyh/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/video_pool](https://www.stalepixels.com/dev/spooge/video_pool/).

## What you need

- A ZX Spectrum Next, with 1 MB or 2 MB.
- The original, `Video Pool.tzx`, 25546 bytes with CRC32 `5A6D4364`, in the folder of `VideoPool.nex`. When it is not there and the Next has WiFi, the game downloads it at the first start.

## How to play

Hit the white ball so that it puts the six others into the pockets.

- Left and right move the mark around the table. The ball goes toward the mark. A key that stays down makes it faster.
- Hold fire for the power, and let go to hit the ball.

A ball counts its number, times the value of the pocket, times the number of the frame, times 10. The value is on the rail beside each pocket, and changes with each frame. Each frame gives a number of shots. A ball in a pocket gives them back.

You lose a cue ball when it goes into a pocket, when it touches nothing, or when the shots are at the end. You have three, and the game goes on until you lose one more.

| Menu | |
|---|---|
| 1, 2 | players |
| S, L | small or large pockets |
| K, I, J, C | keyboard, interface two, Kempston or cursor keys |
| B | begin |
| V | variations: the balls in the order of their numbers, or each into its own pocket |
| E | put the balls where you like, and play from there |
| R | choose the keys |

At the start the keys are M for left, SYMBOL SHIFT for right, and SPACE for fire. CAPS SHIFT and SPACE together end a game.

In the editor, the cursor keys 5, 6, 7 and 8 move the mark and 0 is fire. Fire takes a ball and puts it down.

## Build it

You need git, GNU make, Python 3.9 or later, and Docker with the image `z88dk/z88dk:latest`.

```
git submodule update --init
make release
```

The result is `build/release/VideoPool.nex`. The build does not need the original.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
