![Debug showing voltages](images/panels/computerscare-debug.webp)

Polyphonic voltmeter, sample & hold, and random voltage source.

## A few things to try

- **Voltmeter:** Set Clock to Internal and Input to Polyphonic. Plug a polyphonic signal into **in**.
- **Sample & hold:** Plug an LFO into **in** and a clock into **trg**. Set both modes to Single-Channel. The latest sample is on top, the one before that is on line 2, etc. You can get all 16 of these out of the one output jack.
- **16 random voltages:** Leave the clock plugged in and change Input to Internal. Every clock gives you 16 new voltages. Right-click to set the **Random Generator Range**.

## Clock and input modes

The clock mode decides when to take a sample. The input mode decides what to sample. In Single-Channel mode the little knobs select which channel to use.

| Clock          | Input          | What happens                                                                                     |
| -------------- | -------------- | ------------------------------------------------------------------------------------------------ |
| Single-Channel | Single-Channel | Each clock pushes the previous samples down one line.                                            |
| Single-Channel | Internal       | Each clock replaces all 16 random voltages.                                                      |
| Single-Channel | Polyphonic     | One clock samples the whole cable.                                                               |
| Internal       | Single-Channel | The selected input channel updates its own line continuously. The other lines keep their values. |
| Internal       | Internal       | 16 channels of noise.                                                                            |
| Internal       | Polyphonic     | Watch all the incoming voltages continuously.                                                    |
| Polyphonic     | Single-Channel | Sample the same voltage with several different clocks.                                           |
| Polyphonic     | Internal       | Each clock gets its own random voltage.                                                          |
| Polyphonic     | Polyphonic     | Clock 1 samples input 1, clock 2 samples input 2, etc.                                           |

**trg** advances manually. **clr** clears all the values to 0V. In Internal clock mode they'll fill right back up again.

The polyphonic output carries the voltages on the display. With a polyphonic clock or input mode, the corresponding cable sets the channel count. With both set to Polyphonic you get the smaller of the two counts. Otherwise you get 16 channels. With neither cable patched you also get 16.

## Right-click options

![Debug showing voltages, unipolar bars and note names in three color themes](images/computerscare-debug-basic.webp)

- **Display** picks Text, Bars, or Text + Bars.
- **Text** shows volts, note names with sharps or flats, or MIDI note numbers. Try plugging in the output of a quantizer. 0V is C4. A little more and you'll see how many cents sharp you are. Changing the display leaves the output voltage alone.
- **Bar Style** picks Unipolar or Bipolar. -5V and +5V make bars of the same length. In Bipolar they go in opposite directions. Under **Bipolar Colors**, choose Different to give each direction its own color, or Color 1 or Color 2 for both.
- **Theme** changes the colors. **Visual** includes the text and bar opacity controls.
- **Show Clock Blinkers** flashes the lines as they're clocked.
- **Random Generator Range** sets the range for Internal input and Randomize. Pick 0 to 1V, for instance, to get an octave's worth of random pitches.

### Randomize

Rack's module Randomize command sets all 16 displayed/output values to random voltages using the selected Random Generator Range. It does not randomize the clock mode, input mode, clock blinkers, or channel selector knobs.

_Inspired by ML Modules Volt Meter_
