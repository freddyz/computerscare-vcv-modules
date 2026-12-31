![Laundry Soup](images/panels/laundry-soup-basic-2.webp)

Laundry Soup is a trigger sequencer that takes text as input. If you connect a clock signal to the "clk" input, and type `1` in the top text box, the top "out" output will send a trigger each clock. `2` sends a trigger every 2 clock signals. The pattern: `31` will behave as a `/3` clock divider, followed by a `/1` clock divider, so it will emit a trigger on the 1st and 4th clock signals, and then repeats this pattern forever or until reset.

### Text Input:

Lets represent a clock signal like this:

`xxxxxxxx`

If the value

`2`

is input into a text field, the output signal will be:

`x-x-x-x-`

You can see this illustrated on the scope in the screenshot above.

The input and output of the 2nd row is:

```
31 ---> x--x  (repeating after 4 beats)
```

In the 3rd row, `2131@8`, the `@8` means: repeat the pattern every 8 clock signals. In this case the original pattern has length 7 (2 + 1 + 3 + 1 = 7), so normally it would repeat every 7 clock signals.

```
2131   ---> x-xx--x  (repeating after 7 beats)
2131@8 ---> x-xx--xx (repeating after 8 beats)
```

A rest can be programmed by using the number "0". If Laundry Soup is triggered by 16th notes, the pattern `00004` (or equivalently `0@4,4`) can be used to trigger a snare drum sound on the backbeat.

```
8      ---> x-------
07     ---> -x------
00004  ---> ----x---
```

Another way to generate the backbeat pattern using the @ symbol:

```
0@4,4    --->   ----x---
```

The 5th row shows how multiple patterns can be combined. `311@16,2@16` means: `311` for 16 beats, and then `2` for 16 beats.

```
311@16      ---> x--xxx--xxx--xxx
  2@16      --->                 x-x-x-x-x-x-x-x-

311@16,2@16 ---> x--xxx--xxx--xxxx-x-x-x-x-x-x-x-
```

The bottom pattern could also be written like this, using square brackets:

```
[311,2]@16  ---> x--xxx--xxx--xxxx-x-x-x-x-x-x-x-
```

Comma-separated patterns inside square brackets, and followed by an `@` will sequentially output each pattern for the specified number of beats. For the pattern above, it will output: `311` for 16 beats, and then `2` for 16 beats.

### How to program lengths longer than 9 beats:

To program a rhythm that divides the incoming clock by 16, the proper input is NOT `16`. Values greater than 9 steps must be enclosed in angle brackets `<16>`

```
16      --->   xx-----  (Laundry Soup interprets this as a 1 and then a 6.  This pattern repeats every 7 beats)

<16>    --->   x--------------- (repeats every 16 beats)
```

### Math:

Simple math can be used anywhere an integer length is expected. Operators are evaluated from left to right.

```
2+3    --->   x----       (same as <5>)
8/2    --->   x---        (same as 4)
2^4    --->   x--------------- (same as <16>)
5%2    --->   x          (remainder after division, same as 1)
```

Available operators: `+` add, `-` subtract, `*` multiply, `/` divide, `^` power, `%` remainder.

### Polyphony

Right-click and choose **Set Channel Polyphony** for one row or all six. On **Automatic**, `1;2;3` gives you 3 channels, one for each pattern. Put a `#` anywhere in the formula and you get all 16. If you only want the first 4, set that row's polyphony to 4.

### Polyphonic channel number:

When a row is set to output more than one polyphonic channel, `#` can be used as the current channel number. Channel numbers start at 1, so `#` means channel 1 divides by 1, channel 2 divides by 2, and so on.

```
#      ---> ch1: xxxxxxxx
           ch2: x-x-x-x-
           ch3: x--x--x-

#+1    ---> ch1 divides by 2, ch2 divides by 3, etc.
#*2    ---> ch1 divides by 2, ch2 divides by 4, etc.
```

### Polyphonic patterns:

Separate patterns with semicolons to give different patterns to different polyphonic channels. If there are more channels than patterns, the pattern list repeats.

```
1;2;3  ---> ch1 divides by 1
           ch2 divides by 2
           ch3 divides by 3
           ch4 divides by 1

31;<8>;[311,2]@16
        ---> ch1 uses 31
             ch2 divides by 8
             ch3 uses [311,2]@16
```

### Input Jacks:

![ComputerscarePatchSequencer](images/laundry-soup-inputs-1.webp)

**Global Clock (clk):** Advances all rows that don't have their own clock.

**Global Reset (rst):** Resets all rows that don't have their own reset.

**Individual Clock (clk):** Advances this row one step. If a cable is plugged in, the row ignores the Global Clock.

**Individual Reset (rst):** Resets this row. If a cable is plugged in, the row ignores the Global Reset.

### Output Jacks:

![ComputerscarePatchSequencer](images/laundry-soup-outputs-1.webp)

Right-click **Output Mode** and pick a mode for all six rows, or open a channel submenu to change just one. A checkmark at the top means all six rows agree.

- **Follow Clock** (default) sends 10V on the clocks marked `x` above. Try changing the pulse width on your clock.
- **Gate Toggle** flips between 0V and 10V on each `x`. Reset starts you back at 0V.
- **Trigger (1 ms)** sends a 1 ms pulse on each `x`.

Here's `2` over eight clocks. Each character is 1 ms. `█` is 10V and `_` is 0V.

```
Clock          ██__██__██__██__██__██__██__██__
Follow Clock   ██______██______██______██______
Gate Toggle    ████████________████████________
Trigger        █_______█_______█_______█_______
```

Here's `311` twice through. With three hits per cycle, Gate Toggle starts the second cycle low.

```
Clock          ██__██__██__██__██__██__██__██__██__██__
Follow Clock   ██__________██__██__██__________██__██__
Gate Toggle    ████████████____████____________████____
Trigger        █___________█___█___█___________█___█___
```

**Invert** swaps 0V and 10V in any of the three modes.

**Individual Row EOC Output (eoc):** Always follows the clock on the first step of the pattern, regardless of Output Mode.

### Displays:

The display shows a few things:

- Top row: Which step number the sequence is currently on, starting with 1
- Bottom row: The total length of the pattern
- If the display is red, that means the pattern has a pending change and will switch to the newly typed pattern when it reaches step 1. ie: changing the pattern is sync'd to the old pattern length. Click the display to force the pattern to reset on the next clock.

Rack's **Randomize** writes new formulas in all the rows.

_Inspired by Frank Buss's Formula, Ryan Kirkbride's FoxDot, SuperCollider_

```
莅  氊  莅 氊 氊莅氊 氊氊莅莅  莅氊 莅氊
莅 氊氊   氊      莅莅   莅 氊莅  莅
  氊氊  莅 莅氊 氊  莅 氊 氊氊  氊

莅  氊  莅 氊 氊莅氊 氊氊莅莅  莅氊 莅氊
莅 氊氊   氊      莅莅   莅 氊莅  莅
  氊氊  莅 莅氊 氊  莅 氊 氊氊  氊

莅  氊  莅 氊 氊莅氊 氊氊莅莅  莅氊 莅氊
莅 氊氊   氊      莅莅   莅 氊莅  莅
  氊氊  莅 莅氊 氊  莅 氊 氊氊  氊
```
