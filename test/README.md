# Tests

`test/rules` compares the rules with the original. It compiles `src/rules` on this computer, and runs the player's own copy of the original in a small 48K Spectrum, `test/spectrum`. `test/next` runs the NEX in an emulator.

The tests find what they need in variables of the shell:

| Variable | What it is |
|---|---|
| `VP_ROM` | the ROM of a 48K Spectrum, 16384 bytes |
| `VP_ORIGINAL` | the original, `Video Pool.tzx` |
| `PINESY_HARNESS` | the folder of pinesy-harness, for `test/next` |
| `VP_IMAGES` | a folder for SD card images, for `test/next` |

A C compiler with the name `cc` and Python with Pillow are needed too.

## The rules

```
python3 test/rules/run.py               all parts, with one seed for the shots
python3 test/rules/run.py aims racks    some parts
python3 test/rules/run.py 5             260 shots of seed 5
```

- `aims`: the aim and the power, with keys that change at random.
- `values`: the shots of each frame.
- `racks`: the way of each ball at the start of a frame.
- a number: whole shots, from the rack and from random places, with both sizes of pockets and all variations. Every ball is the same after every tick: place, speed, friction, pocket and flags.

`games.py` compares whole games: `src/play/play.c` and the original get the same shots, and the state at the start of each aim is the same. A seed from 100 on has one ball on the table, so that frames end.

```
python3 test/rules/games.py 1 2 3 101
```

`sound.py` compares each tone with the speaker of the original.

## The program

```
python3 test/next/run.py test/next/steps/game.steps 60
```

A file of steps has the keys, and what to write or show at which tick. `test/next/drive.lua` has the list of commands. The second number is how many seconds the machine runs at most. The output and the pictures go to `build/test/next`.

The rules in the NEX come from another compiler than those of `test/rules`. `shots.py` makes the steps for six shots, and then compares each tick of that run with the rules on this computer:

```
python3 test/next/shots.py write build/test/shots1.steps 1
python3 test/next/run.py build/test/shots1.steps 70
python3 test/next/shots.py check build/test/next/shots1/out.txt
```

With `VP_60=1` the machine runs at 60 Hz. The `time` lines of `test/next/steps/time.steps` show how long 500 ticks take: about 10 seconds at both speeds.

`run.py missing` starts the program with no original on the card. With WiFi it gets the file from the server.

## The original in other files

`python3 test/leaks.py` looks for data, texts and code of the original in the NEX and in every file that git would take.
