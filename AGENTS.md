# VideoPool

A NEX program for the ZX Spectrum Next, written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/VideoPool.nex`. `make release` builds `build/release/VideoPool.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours, and the place of the loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- A `.z80` file is unpacked to RAM at start-up, from its `page` in `game.cfg` on.
  A place in it is a place in the unpacked memory, in every table, tool and call.
  `tools/originals.py` gives the tools those bytes.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h` or `src/disk/regions.h`: `make`
writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `gfx/pictures.json` gives out the pages that
the original's data and pictures use, and `game.cfg` those of a `.z80`.
`src/spooge.h` has the ones below.

## This game

`docs/map.md` describes the original: its data, its rules and its times. `tools/map/map.json` has every item, and `tools/map/check.py` decodes them.

| Place | What is there |
|---|---|
| `src/main.c` | the start, then intro, menu, game, again and again |
| `src/play/play.c` | a game: aim, shot, points, fouls, frames, and the change of player. Main memory |
| `src/rules/` | bank 16: `balls.c` the physics and the start of a shot, `turn.c` the aim, the power and what a player has, `rack.c` how the balls come in. `state.c` is in main memory |
| `src/view/` | bank 17: `draw.c` Layer 2, `view.c` the sprites and the panel |
| `src/front/` | bank 18: `menu.c`, `editor.c`, `intro.c`, `fame.c` |
| `src/sys.c` | the interrupt, the clock, bytes of the original, texts, boxes |
| `src/sound.c` | tones, as samples that the copper writes to a DAC |
| `src/keys.c` | the four ways to control the game |

`src/game.h` has the table of pages, and what the parts give each other.

- **Rules never draw.** They compile on any computer, and `test/rules` compares them with the original. Run it after each change of `src/rules` or `src/play`.
- **A tick is 1/50 second.** `tick()` sends the sprites, makes sound, and waits for the next tick. At 60 Hz the interrupt leaves out one in six. All times in the code are the original's, in ticks.
- **Texts are not in the source.** `text(address)` prints a record of the original. A new place in the source gets the address from the map, never the text.
- **MMU2 and MMU3 are windows.** Each function that uses one maps it first. Before a read of the card, MMU3 has page 11.
- **Banks call each other through main memory** with `CALL`, `ASK` and `ASK_U8`. `sp.py audit` finds a call that does not.

### The picture

Layer 2 is 320x256, and the original's screen starts at 32, 32. `data/scenes.bin` has the scenes, their palettes, and the sprites that the original does not have. `tools/art/scenes.py` paints them from nothing and writes the file. `draw_scene` unpacks one to `PAGE_CLEAN` and copies it to Layer 2, so a text goes away with a copy from there.

The table in the scene has the sizes of the original's cushions, but the rules do not read it: they have the numbers themselves. Change both or none.

Letters are the original's bits with colours by row. They have no mask, because each text gets its colour when it is drawn.

The balls are masked pictures. `tools/art/balls.py` paints them over the original's and writes their palette. After a change:

```
python3 tools/art/balls.py && tools/masks.py make balls
python3 tools/art/scenes.py
```

Sprites, from the top: the aim, the pen, the balls and those in the tray, the cue balls that are left, the shadows. `SPRITES` is the most that a picture has.

### The sound

The original's speaker has one tone at a time, so there is one here. A new tone ends the one before, except the touch of a ball, which waits for silence as in the original.

### What is not as in the original

- With 6 or 7 balls in motion the original loses interrupts and gets slower. Here the balls keep their speed.
- The value of each pocket is on the rail beside it, not in the corner of the screen above or below it.
- The aim, the balls and the pen have their own colours, and the balls have a shadow.

### Release builds

The release has the deeper search of the compiler, and its code differs from the debug build. Test the release. A shift by a variable count, such as `128 >> (x & 7)`, inside a loop lost its count in a release build, so the loops here move one bit along instead.
