# The original

Video Pool, OCP 1984, for a 48K Spectrum. This page says where its things are and how it plays. `tools/map/map.json` has every item with its place, and `tools/map/check.py` decodes them from the player's file. Addresses are those of the running game.

## The file

`Video Pool.tzx` has a BASIC loader, a fast loader that runs at 0xF000, and one long block. The data of the long block is plain. It is at offset 545, has 25000 bytes and loads at 0x8000, so an address is at offset `545 + address - 0x8000`. The game starts at 0x8000 and nothing moves. There is no loading screen.

The code ends at 0xC590. After it come pieces that nothing uses, and the stack below 0xD000. The balls, the tables and the font follow, to 0xE013.

## Time

The interrupt comes 50 times a second and is a tick. A list at 0x91DF has room for 25 tasks of 4 bytes: address, period, count. The interrupt goes through it and calls a task every period + 1 ticks (0x9155). A task runs first in the tick in which it is added, or in the next one when its place in the list is already behind.

- While the player aims, the tasks are, in order: the power and the start of the shot (0x8506), the power bar (0x934D), the speed of the aim (0x8546), its place (0x85EB), and the controls (0x8106). So a key works one tick later.
- While the balls roll: the picture (0x827E), the balls (0x86C1), the end of the shot (0x8357), the message of a foul (0x9CB7).
- In both: the name of the player blinks every 21 ticks (0x96E6). With one shot left, the word at the shots changes every 26 ticks (0x970E), and while the player aims there is also a beep every 26 ticks (0x9CA7).

All other code waits with HALT, with the tasks off (0x80DE). The main loop at 0x8069 makes the sound of the last touch and looks for CAPS SHIFT + SPACE, which ends the game.

With 6 or 7 balls in motion, for about a second after a break, a tick takes longer than 1/50 second and the original loses interrupts.

## The table

The screen has the table in rows 48 to 183. Balls have a radius of 8 pixels, and a place is the centre of a ball. A ball has 14 bytes at 0x8A88: x and y (8.8 bits), speed x and y (signed, 8.8, for each tick), friction x and y (signed bytes, added to the speed at each tick), the place on the screen, the pocket, and flags: 7 on the table, 6 moves, 5 in a pocket, 4 not drawn yet. Ball 0 is the cue ball. The second player's seven balls follow.

The balls start at the places in 0x9D5D.

### A tick of the balls (0x86C1)

For each ball that moves, in order:

1. The friction is worked out again for one ball in each tick, in turn. A counter (0x8B4C) goes from 0 to 6, and the ball is 6 less the counter.
2. The speed is added. x stays between 7 and 248, y between 55 and 176.
3. Balls meet.
4. Cushions and pockets.
5. The friction is added. A speed that would change its sign becomes 0. With both at 0 the ball stops.

When there were 7 or more touches in the pass, the whole pass runs again in the same tick. A meeting counts 2 and a cushion 1.

**Going back.** A ball that is too deep in something goes back by its speed, halved until both parts are below a pixel, again and again until the table says that it only touches (0x8E33).

**Friction (0x90F5).** Both speeds are doubled, up to 8 times, until bit 11 of one is set. The high bytes give an index, 16 y + x, in 8 bits, into the table at 0xDD3A. Its low half is the friction of x and its high half that of y, against the speed.

**Two balls (0x87EF).** With a distance below 16 in both, the table at 0xDBFA (16 dy + dx) says: bit 7 too deep, 0 nothing, else the number of the way they touch. Only a ball that was too deep, and went back, meets the other. When it met more than one, only the last counts. If they already go apart, the fractions of the place become 0x80 and nothing else happens. Otherwise the table at 0xDE3A has three words for each way: `xx`, `yy`, `xy`, in 1/256, with 256 for all. With d as the speed of the other less that of the ball, the ball gets `xx dx ± xy dy` and `yy dy ± xy dx`, and the other loses the same. The sign is + when both differences of place have the same sign. A product is rounded to the nearest. A way of 0 after going back reads behind the table: a fault that the original has.

**Straight cushions.** They turn a ball at x 17 and 239 (left and right) and at y 65 and 167 (above and below).

**Corner pockets.** Above y 67 and below 164 at the sides, the ball is in the way to a corner pocket. Its distance from the diagonal must stay below 2. At 2 or 3 it turns: the speeds change places. With more, it goes back first. With large pockets the numbers are 71, 160, 6 and 7.

**The middle pockets.** Between x 125 and 130 nothing stops the ball. The points of the cushions are at x 118 and 137, y 58 and 173, and the table at 0xDCFA (8 dy + dx) has their shape. With large pockets: 122 to 133, and 115 and 140.

**In a pocket (0x8B71).** x below 8 or from 248, or y below 56 or from 176. Pockets count 1, 2, 3 above from the left, and 4, 5, 6 below from the right.

Potting ends the ball in the next tick: it shows in the row above the table, 24 pixels for each number.

### The shot

The aim goes round a rectangle, x 3 to 252 and y 51 to 180, 756 steps in all. It starts at the right, y 115, one above or one below, by the R register. A key sets the direction by the side where the aim is, at 1 step a tick. Each 10 ticks add 1, up to 6.

The power grows by 2 a tick while fire is down, and goes from 132 to 0. Above 126 it counts as 126. When fire comes up with a power above 0, the cue ball gets `16 x power` in the direction of the aim, in 1/256 pixel for each tick, rounded to the nearest. The original uses the ROM's calculator for this.

## A game

A player has a score, a frame, 3 cue balls, and a turn from 0 to 5 that says what each pocket is worth: pocket p has the value `turn + p`, less 6 when it is above 6. The turn starts at 0 and goes down by 1 for each new frame.

| Frame | 1, 2 | 3 to 5 | 6 to 9 | 10 to 99 |
|---|---|---|---|---|
| Shots | 5 | 4 | 3 | 2 |

Variation 1 adds 2 shots, and variation 2 adds 3.

**After a shot (0x8357).** When all balls are at rest:

1. The message of a foul, if there was one: 78 ticks in all.
2. If there was none and the cue ball is still there: a shot that touched no ball is a foul. A shot with no ball in a pocket takes one from the shots, and at 0 it is a foul.
3. The points. A ball counts `frame x ball x pocket value`, and the screen shows ten times that. The formula appears part by part, 15 ticks each. The sum is counted in steps of `sum / 128`, rounded, and 1 more, one step each tick with a beep that gets higher. The shots start again.
4. After a foul, or with the cue ball in a pocket, a cue ball is lost, with two low tones. The first loss after the last cue ball ends the game. With two players, the other one goes on, with their own balls and score.
5. With all six balls in, the next frame starts, up to 99.

The cue ball comes back at 40, 115, or further right when a ball is there.

**Fouls** are 1 no ball touched or no shots left, 2 a ball in while a lower one is on the table (variation 1), 3 a ball in a pocket with another value than its number (variation 2). A foul counts only the first time in a shot, and not when the cue ball is gone.

**A frame starts** with FRAME and its number for 75 ticks. Then the balls come in along the paths at 0xA0C4, six ways, two frames each. The commands of a path are 0 end, 1 x y be here, 2 n dx dy move n times, 3 n wait. The cue ball gets a random fraction of a pixel.

**The end.** GAME OVER for 250 ticks or to a key. A score that is above one of the three in the hall of fame asks for a name.

CAPS SHIFT, SPACE, 1 and 0 together in a menu switch on endless cue balls.

## The controls

| Choice | Keys |
|---|---|
| Keyboard | left M, right SYMBOL SHIFT, fire SPACE. The player can change them |
| Interface two | 6 or 1 left, 7 or 2 right, 9 or 4 up, 8 or 3 down, 0 or 5 fire |
| Kempston | port 0x1F |
| Cursor | 5, 8, 7, 6, and any other key for fire |

The editor uses the cursor keys when the choice is the keyboard.

## The pages

Each text is a record: row, column, attribute, length, letters. Bit 7 of the attribute is for letters of double width. A page is a list of addresses that ends with 0: 0xB464 the menu, 0xB731 the variations, 0xAD3D the page for a name. Small letters and digits are at 0xDEF4, and the others are the ROM's.

- **The intro** starts when nobody touches a key for 1500 ticks in a menu. The logo at 0xBA86 has 37 lines of runs, for 72 rows. A row slides in from the left at 4 pixels a tick, and each row starts 5 ticks after the one above. The letters turn around their axis with the widths at 0xBC74 and 0xBC89, from 21 angles. The pen goes one pixel a tick along the way at 0xDA80. The commands are in `front/intro.c`.
- **The hall of fame** has three flags at 0xAC08, 71 bytes each: score, name, and the place at 11 and 12. The flags of lower scores go down, and the new ones come up, a pixel a tick.
- **A name** has 7 letters from the grid at 0xB167, and goes to the middle at the end. A key that stays down moves the mark after 7, 6 and fewer ticks.
- **The editor** moves its mark by 1 pixel a tick, and 1 more every 16 ticks, up to 5. A ball that the player carries moves by the rules above.

## The sounds

All are square waves of the speaker. Half a cycle of the ROM's beeper takes `4 x pitch + 118` T-states.

| Sound | Half a cycle | Cycles |
|---|---|---|
| Two balls touch | 809 T | 20 |
| A cushion | 1179 T | 12 |
| A pocket | 9319 T | 6 |
| A key in a menu | pitch 1000 | 21 |
| A letter of a name | pitch 1200 | 23 |
| The last shot | pitch 500 | 11 |
| A point | pitch 1200, 10 less each time | 6000 / pitch + 1 |
| A cue ball is lost | pitch 8350, then 10750 | 27, then 24 |

A touch that comes while the sound of another one plays makes no sound.
