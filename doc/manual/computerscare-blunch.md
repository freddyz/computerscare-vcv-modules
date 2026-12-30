![Blunch panel](images/panels/computerscare-blunch.webp)

Blunch is a text-based clock and trigger sequencer. Write and edit patterns live for up to 16 independent clocks.

A simple starter formula would be `109bpm`, which will emit a 109bpm clock. It can get as complicated as you like, eg: `90bpm@3 120bpm@4` which emits 3 triggers at 90bpm, and then 4 at 120. `{3hz|5hz}#4` will randomly choose between 3hz and 5hz each clock, and will emit an "End-of-Block" (EOB) trigger every 4 clocks.

## Quick start

1. Connect **out** to a trigger or clock input.
2. Select **Ch 1** in the top-right channel selector.
3. Write `120bpm` and press **Ctrl/Cmd+Enter** to submit and start the line.
4. Try `[300 400]ms` for alternating 300 ms and 400 ms intervals.
5. Add another formula on a new line. With automatic Line advance, Blunch plays each line in turn and loops the page.

The **Run** button enables or disables playback.

## Pages, lines, and blocks

- **Channel/page:** one channel's complete set of formula lines.
- **Line:** one formula, containing one or more clock blocks.
- **Block:** a clock value with any repeats, rests, or other modifiers attached to it.

With automatic Block and Line advance enabled, Blunch finishes each block, continues through the line, and then moves to the next line. After the last line, the page repeats.

## Basic language reference

### Clock values and units

| Formula   | Meaning                                           |
| --------- | ------------------------------------------------- |
| `120bpm`  | 120 beats per minute: one pulse every 0.5 seconds |
| `2hz`     | Two pulses per second                             |
| `500ms`   | One pulse every 500 milliseconds                  |
| `.5s`     | One pulse every half second                       |
| `2min`    | One pulse every two minutes                       |
| `1:30min` | A one-minute, thirty-second interval              |
| `120`     | A number without a unit uses Default number unit  |

Decimals can begin with a dot: `.5s` and `0.5s` mean the same thing. The context menu’s **Default number unit** selects BPM, seconds, milliseconds, Hz, minutes, millihertz, or kilohertz for bare numbers. BPM is the initial setting. Explicit units always override it. The setting applies when a line is next submitted; existing Next and Now formulas keep their units. Clock values must be positive. Units are case-insensitive. `s`, `sec`, and `seconds` are equivalent; `m`, `min`, and `minutes` are equivalent. Additional unit spellings include `rpm` for BPM, `cps` for Hz, `mhz` for millihertz, and `khz` for kilohertz.

### Sequential values and brackets

Separate clock blocks with spaces or commas:

```text
300ms 400ms 500ms
```

Brackets group a sequence and let its values share a unit:

```text
[300 400 500]ms
```

Both examples play 300 ms, 400 ms, then 500 ms. An explicit unit inside a group takes precedence over its shared unit: `[300ms 2hz]s` keeps those two explicit units.

### Nested sequences: parentheses

Parentheses mean "play the next one of these each time you get here."

```text
(.5 .7 (.3 .4))s
```

This plays:

```text
.5s .7s .3s   .5s .7s .4s
```

The first time through you get .3, the next time .4, then back to .3.

For two changing sequences:

```text
((1 2) (3 4 5))s
```

Equivalent to: `[1 3 2 4 1 5 2 3 1 4 2 5]s`. It repeats when both inner sequences return to their beginnings.

A parenthesized sequence immediately following a block alternates with that preceding block. For example, `500ms (300ms 400ms)` plays `500, 300, 500, 400` ms.

Use brackets for a straight sequence; use nested parentheses when items should advance on successive turns. Inside brackets, a nested parenthesized group advances once per pass: `[90 100 110 (120 144)]` plays `90 100 110 120`, then `90 100 110 144`. A bracketed sequence plays all its values when its turn arrives: `(1 (2 3 [3 2 1]))hz` plays `1, 2, 1, 3, 1, 3, 2, 1`, then repeats.

### Repeats: `@`

| Formula             | Meaning                                                            |
| ------------------- | ------------------------------------------------------------------ |
| `120bpm@4`          | Play four pulses at 120 BPM before advancing                       |
| `120bpm@2s`         | Keep this clock for two seconds                                    |
| `120bpm@{2\|4\|8}`  | Randomly choose a repeat count of 2, 4, or 8                       |
| `120bpm@(2 4)`      | Alternate repeat counts of 2 and 4 on successive visits            |
| `[300 400]ms@2`     | Repeat each value twice: 300, 300, 400, 400 ms                     |
| `120bpm@(2 (3 4))`  | Alternate repeat counts 2, 3, 2, 4 on successive visits            |
| `[120 91 62]@[2 3]` | Repeat each clock twice on the first pass, three times on the next |

Square brackets also work for repeat sequences: `120bpm@[2 4]` is equivalent to `120bpm@(2 4)`. `[120 91 62]@[2 3]` gives each clock two pulses on its first visit, three on its next, then alternates.

Nested repeat arguments follow the same interleaving rules as clock sequences: `@(2 (3 4))` selects **2, 3, 2, 4**. A bracketed child plays its whole sequence on its turn: `@(2 [3 4])` selects **2, 3, 4**.

A repeat attached to a group applies to its individual blocks. It does not mean repeating the entire group as a single unit.

### Rests: `~`

Put a tilde before a value or group to keep its timing but silence its output:

```text
500ms ~500ms
```

This alternates a pulse with a silent interval. `~500ms@4` rests for four clock intervals. `~@2s` is a two-second rest without a clock value.

### Probability: `?`

`120bpm?75` gives the block a 75% chance of playing; otherwise it rests for the same timing. A bare `?` means 50%.

Put probability before repeat and total-length modifiers:

```text
120bpm?75@4
```

### Skip probability: `??`

`120bpm??75` plays with a 75% chance; otherwise it skips straight to the next block without spending time on a rest. Bare `??` means 50%.

```text
1s? 2s?
1s 2s??
1s !2s??25
1s $2s??75
```

The first line always takes three seconds, including any rests. In the second, a skipped `2s` leaves consecutive one-second triggers. `$` and `!` work as with `?`. A failed check skips the current block and its remaining repeats. An enclosing fixed `#` duration still controls the length of its group. If every block skips, output stays silent and retries on a later clock; it cannot spin indefinitely.

### Random choices and ranges: `{}`

| Formula             | Meaning                                             |
| ------------------- | --------------------------------------------------- |
| `{90\|120\|150}bpm` | Randomly choose one of three tempos                 |
| `{90-150}bpm`       | Randomly choose a value in the range                |
| `{300ms\|.5s\|2hz}` | Randomly choose between clocks with different units |
| `{2hz\|~2hz}`       | Randomly choose a clock or a rest                   |

Choices are redrawn as the block is revisited. The **Seed** control makes those choices repeatable when its combined knob/CV value is positive.

### Random mode: `$` and `!`

Prefix a block with `$` to make its choices, ranges, and probability always seeded. Prefix it with `!` for fresh randomness regardless of Seed:

```text
${80|120|160}bpm
${100-140}bpm
$120bpm?50
!{80|120|160}bpm
!{100-140}bpm
!120bpm?50
```

`$` uses the signed combined Seed knob/CV value: zero and negative values are valid seeds, and different negative seeds give different patterns. It follows the same seed-latching boundaries as ordinary seeded patterns. `!` ignores Seed. Without a prefix, behavior is unchanged: positive Seed is repeatable; zero or negative Seed uses fresh randomness.

A prefix on a group applies to its blocks, including random repeat and length arguments. An inner prefix overrides it; blocks outside the group are unaffected:

```text
$[120bpm?50 !{80|160}bpm]
```

### Total length: `#`

Use `#` to set how long a block or group occupies before moving on:

| Formula          | Meaning                                                |
| ---------------- | ------------------------------------------------------ |
| `120bpm#8`       | Run for eight clock ticks                              |
| `[300 400]ms#4s` | Cycle this group for four seconds                      |
| `120bpm#4x`      | Run until four rising edges arrive at external clock X |

In `{120bpm|240bpm#2}#4s`, choosing `240bpm#2` holds that choice for two pulses; the whole formula still lasts four seconds. Faster clock values produce more pulses within that same duration.

Total lengths can also use random choices, such as `120bpm#{4|8}`. Modifiers go in the order **probability, repeat, total length**: `120bpm?75@2#4s`.

### External clocks: `w`, `x`, `y`, `z`

The letters refer to the four external clock inputs:

- `x` follows external clock X.
- `x@4` stays on X for four pulses.
- `120bpm@4x` runs its internal clock until four X pulses have elapsed for the repeat.
- `[120 90]bpm#4x` cycles the group until four X pulses have elapsed in total.

External clocks can be used in sequences and random choices just like internal clock values.

## Editing and selecting channels

**All** shows one line per channel. Put the cursor on a line and hit **Tab** to see the whole page for that channel. Tab again to go back. You can edit channels above the current polyphony too. They're the faded ones.

In All you can edit a single-line channel any time. If it has several lines going by, hit Tab to edit them, pause playback, or turn **Line advance** off.

Click or drag across rows to select channels. **Shift+click** or **Shift+Up/Down** extends the selection. **Ctrl/Cmd+click** adds or removes a channel. **Play** applies your edits and starts the selection. **Stop** stops it. **Run** turns the whole thing on and off. Blunch remembers which channels were playing when you save the patch.

Right-click a row to play or stop that channel or copy its formula. On a channel page you can right-click a line to start there.

### Editing during playback

Say you've got `120bpm@8` going on the first line and `90bpm@4` on the second. You want to change the 120 to 150 without hearing all the numbers you type on the way there.

With **Auto-stage valid edits** on and **Wait** set to **Next visit**, edit the first line while the second is playing. Next time around you'll get 150. A typo marked in red won't stop the clock.

Want to change both lines at once? Turn Auto-stage off, set **Wait** to **Page**, make your changes and hit **Ctrl/Cmd+Shift+Enter**. Both changes go in when the page comes around again.

**Ctrl/Cmd+Enter** submits and starts playback, respecting Wait. **Ctrl/Cmd+Space** starts all channels with your edits right away.

### Draft, Next, and Now

| View      | Meaning                              |
| --------- | ------------------------------------ |
| **Draft** | The formulas you are editing.        |
| **Next**  | Submitted formulas waiting to start. |
| **Now**   | The formulas currently playing.      |

Press **F7** to cycle through these views. Next and Now are read-only; typing returns to Draft. Patches save all three views.

**Unstage changes** removes Next but keeps your Draft. **Revert changes** restores Draft from Next, or from Now if nothing is waiting.

The **x** button beside Stop discards Draft edits first. If there are no Draft edits, it cancels Next. **Shift-click** discards both. **Esc** does the same for the focused line, or the selected channel in All view. With no changes on the focused line, Esc returns to All view.

Use the usual copy, cut, paste, and select-all shortcuts. In All view, copied or pasted lines span successive channels. Open a playing multi-line channel to cut or replace its text.

Undo with **Cmd/Ctrl+Z**; redo with **Cmd/Ctrl+Shift+Z** or **Cmd/Ctrl+Y**. Undo changes Draft. Auto-stage and Wait control when the restored text enters playback.

## Controls

- **Run:** master playback enable.
- **Block / Line / Page:** momentary reset buttons for the current block, line, or whole channel page. Their inputs perform the same resets.
- **Time:** speeds up or slows down internal timing. Each +1 doubles the speed; each −1 halves it.
- **Seed** goes from 0 (Random) to 10. Use a positive seed to get the same random choices again. `$` uses even a zero or negative seed. `!` is always random.
  Each channel picks up the new seed when you start or reset it, or when its seeded pattern repeats (including an enclosing `#` group). With Seed CV patched, Blunch waits 1 ms to read it. This gives a sequencer clocked by EOB, EOL or EOP a chance to get the next seed ready.

- **Polyphony:** choose 1–16 output channels, or Auto. Auto extends to the highest channel with an activated formula. New modules default to Auto.
- **Edit/Set:** switch between formula editing and Settings (F8).

### Gate length

At 120 BPM you get a clock every half second. With **Gate** at 50% (the default), the gate is high for a quarter second. Change the tempo and the gate length changes with it.

- Below 0 you get 1 ms triggers.
- At 0 you get nothing.
- At 100% consecutive gates can run together.

Changes take effect on the next pulse. Rests stay low. EOB, EOL and EOP are always short triggers.

For external clocks Blunch uses the time between the last two pulses. Until it gets two pulses you get 1 ms triggers. A new pulse cuts the previous gate short.

## Inputs

| Input                   | Behavior                                                                                                                                                                                |
| ----------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **Run**                 | In Gate mode, above 1 V permits playback; low pauses it. In Trigger toggle mode, rising edges toggle playback. Unpatched permits playback while Run is on.                              |
| **Block / Line / Page** | Mono triggers (channel 1); rising edges around 1 V reset the corresponding playback scope. Resets follow the Run/transport state.                                                       |
| **Time CV**             | Mono, channel 1. Adds to Time at 1 V/octave. Combined range is −5 to +5: 1/32× to 32× speed.                                                                                            |
| **Seed CV**             | Mono, channel 1. Adds one seed unit per volt to the knob. Zero or negative totals select fresh randomness for unprefixed blocks. `$` uses the signed total as a seed; `!` ignores it.   |
| **Gate length**         | Adds 10 percentage points per volt to Gate. Mono broadcasts; poly addresses matching channels. Negative totals produce triggers; zero is silent; positive totals give gates up to 100%. |
| **W / X / Y / Z**       | Clock: channel 1, rising edges around 1 V. Scan: 0–10 V sampled at advance boundaries; mono broadcasts, poly addresses matching channels.                                               |

Run supports polyphony: a mono cable controls every active channel; poly channels control matching sequencer channels. Channels without a matching Run CV channel pause while that cable is connected. Turning the Run button off stops all channels regardless of its input.

## Outputs

All outputs use the selected polyphony, with one signal per sequencer channel.

| Output    | Signal                                                            |
| --------- | ----------------------------------------------------------------- |
| **out**   | 10 V triggers (1 ms) or gates with adjustable length              |
| **phase** | A 0–10 V ramp showing position within the current clock interval  |
| **EOB**   | End of Block: a 10 V trigger when playback moves to another block |
| **EOL**   | End of Line: a 10 V trigger when the current line completes       |
| **EOP**   | End of Page: a 10 V trigger when the page wraps to its beginning  |

For an external clock, phase estimates the period from incoming edges. It needs two edges to establish a period and holds at 10 V if the clock stops. Playback highlights appear only for channels that are playing.

## Settings

Click **Edit** or press **F8**. Use **Up/Down** to get around, **Enter** or **Space** to choose something and **Esc** to go back. Press **F8** again or click **Set** to get back to the formulas. The clocks keep going while you're in here.

### Help

Try **Settings → Help → Language**. Use the arrow keys to pick an example, hit **Enter** to copy it, then **F8** and paste it into a line.

## Playback display

Right-click **Visual → Blinkers** and choose **Full**, **Minimal** (the default), **Text**, **Border** or **Off**. You can turn the progress bars on and off separately under **Visual → Bars**.

## Context-menu timing options

- **Block advance:** Automatic advances when the current block finishes. Off holds the current block. External W/X/Y/Z advances on the selected input.
- **Line advance:** Automatic advances after the current line. Off keeps it looping. External W/X/Y/Z advances lines on the selected input.
- **Wait:** applies submitted text immediately, at a Clock/Block/Line/Page boundary, on an external W/X/Y/Z edge, or on each edited line’s Next visit.
- **Line scan / Block scan:** Off advances sequentially. W/X/Y/Z samples 0–10 V to select a line/block at the configured advance boundary.
- **Auto-stage valid edits:** stages valid edits automatically; Wait controls activation.
- **Run input:** choose Gate or Trigger toggle behavior.

## Channel sync

Say you've got a bunch of different tempos going and you want them to start together every 4 seconds. Put `120bpm#4s` on channel 1. Under **Sync** choose channel 1, **End of Line** and **Current line**. Faster patterns might get through several times and longer ones will get cut off.

You can also sync to the end of a block or page, and restart at the current block or the beginning of the page. Stopped channels stay stopped. If you stop the source channel or turn the polyphony down below it, the others keep going on their own. **Free** (the default) turns sync off.

## Keyboard shortcuts

**F8** opens or closes Settings.

Hold **backtick** or **F2** while Blunch is hovered or focused to show its shortcuts. Release to hide it. Editing is blocked while the popup is visible. **Shift+backtick types `~`**, the rest operator.

| Shortcut             | Action                                                                              |
| -------------------- | ----------------------------------------------------------------------------------- |
| Ctrl/Cmd+Enter       | All: apply and start selected channels; channel view: submit and start focused line |
| Ctrl/Cmd+Shift+Enter | Stage the changed lines on the page                                                 |
| F7                   | Cycle Draft / Next / Now                                                            |
| Enter in All view    | Stay in All view                                                                    |
| Tab / Shift+Tab      | Switch between All and channel view                                                 |
| Esc                  | Cancel / return to All                                                              |
| Ctrl+[ / Ctrl+]      | Previous / next channel                                                             |
| Ctrl/Cmd+,           | Stop the selected channels                                                          |
| Ctrl+/               | Toggle Run                                                                          |
| Ctrl+.               | Stop all                                                                            |
| Ctrl/Cmd+Space       | Apply Draft and start all, bypassing Wait                                           |

The transport/navigation shortcuts labeled Ctrl use the Control key on macOS too. Standard text editing uses the usual platform modifier.

## Randomize

Rack Randomize replaces the selected line with a short clock formula. In All view it acts on the selected channel's displayed line. Polyphony and other controls stay as they are.

For custom recipe collections, see [Random-template customization](https://github.com/freddyz/computerscare-vcv-modules/blob/master/doc/development/blunch-random-templates.md).

## Panel layout

Drag either edge to resize Blunch. Right-click **Editor → Theme** for Mauer, Garnett, Moss or Puckett. Font and line wrapping are in **Editor** too. **Steady line height** fits all 16 rows in the display. Turn it off to adjust the line spacing independently of the text size.

If you want a whole lot of room to type, try **Panel → Max visual**. Hover over the little jacks to see which is which. Click **Normal UI** to get the knobs back.

## Scanning lines and blocks

In Playback settings, choose **Line scan** or **Block scan**, then W, X, Y, or Z.
0–10 V selects across the available lines or blocks. The existing **Line advance**
and **Block advance** settings determine when the voltage is sampled: Automatic
waits for completion; External waits for that clock; Off holds the current selection.
Voltage changes between boundaries do not interrupt playback. Mono scan voltage
controls every channel; polyphonic scan voltage addresses matching channels.
Blank lines are skipped. Scan Off keeps sequential advancement.

## Bake Time into formulas

Choose **Bake Time into formulas** in the context menu (also in Settings →
Playback) to fold the Time knob into all channels’ Draft, Next, and Now formulas,
then reset Time to zero. CV is ignored and remains patched. At Time +1, for example,
`100bpm` becomes `200bpm` and `500ms` becomes `250ms`. Timed `@` and `#` limits
also scale; repeat counts, probabilities, and external-clock references do not.
Colon times become
seconds. Correct invalid drafts before baking. Playback keeps its position and
current random choices. The action supports Undo/Redo.
