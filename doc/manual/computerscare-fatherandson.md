![Father & Son Patch Sequencer](images/panels/patch-sequencer-basic-2.webp)

Patch matrix with 16 scenes. Inputs are on the left, outputs are along the bottom. By default, turn on a few buttons in the same column and those inputs get added together.

### Buttons:

**Patch Matrix:** Each row is an input and each column is an output. So, to connect input 3 to output 1, turn on the 3rd button down in the first column.

Green buttons show the scene you're editing. The scene that's playing has red blocks behind the buttons. Right-click and choose **Themes > Classic** for the two little red dots instead. You can have a lot of fun setting these up while the thing is running.

Click the active step number to jump to any step in the sequence. Click the edit step number to edit any of the 16 steps.

**Clock (clk):** Moves to the next active step. If the sequence length is set to greater than 1, the red lights in the patch matrix will change.

**Reset (rst):** Resets the patch sequencer to step 1.

**Previous/Next Editing Step (< and >):** Move to edit the previous or next step. Note that this will always cycle from 1 to 16 no matter what number of steps the knob is set to.

### Knobs:

**Number of Steps:** Choose between 1 and 16 steps.

### Input Jacks:

**Inputs:** 10 input jacks for any sort of signal you want.

**Clock (clk)** and **Reset (rst)** do the same thing as the buttons.

**Scan:** 0 to 10V covers all the steps on the steps knob. With 4 steps, each gets 2.5V. Negative voltages wrap around, so -1V gets you step 4. Try a -5 to +5V sawtooth.

Normally the active step follows the scan voltage and ignores clock and reset. Right-click and turn on **Clocked scan** to read the voltage only when you clock it. Reset goes back to step 1 until the next clock.

**Randomize (shuf):** Randomizes the patch matrix. Does the same thing as the 'randomize' selection from the right-click menu. There are some randomization options available via the right-click menu:

### Which Step to Initialize

Mod+I clears the **Edit step** by default. Right-click and choose **Which step to initialize** to clear the **Active step** or **All steps** instead. The number of steps stays the same.

### Randomization Options:

**Only Randomize Active Connections:** On by default. Each patched output picks one of the patched inputs. Turn this off to randomize the whole grid, including the unpatched rows and columns, using the method below.

### Which Step to Randomize (3 options):

**Edit step:** The patch matrix for the step that is currently being edited will be randomized

**Active step:** The patch matrix for the step that is currently active will be randomized

**All steps:** All patch matrices for all steps will be randomized

### Output Column Randomization Method

With **Only Randomize Active Connections** off, each output column gets one of the following treatments.

**One or none:** 70% chance that one randomly-selected input button will be enabled

**Exactly one:** Exactly one randomly-selected input button will be enabled

**Zero or more:** Each input button has a 20% chance of being enabled

**One or more:** One randomly-selected input button will be enabled, and the rest have a 20% chance each of being enabled

### Output Jacks:

Right-click and choose **Column operation**. This setting applies to all 10 columns, poly channel by poly channel. Only patched inputs with a button on and a signal channel present count. An empty column puts out 0V.

- **Sum** adds the voltages together.
- **Max** and **Min** pick the highest or lowest voltage.
- **Average** adds them up and divides by the number of inputs.

For **Boolean** operations, 1V or more is high. Outputs are 0V or 10V.

- **AND** goes high if all the inputs are high.
- **OR** goes high if any input is high.
- **XOR** goes high if there's at least one high and one low, like the Doepfer A-166.
- **NAND**, **NOR** and **XNOR** invert the above.

With just one input, AND, OR and XOR turn it into a gate. NAND, NOR and XNOR invert it.

Right-click and choose **Output Polyphony**. On **Automatic**, each output takes the largest channel count of the inputs connected to it in the current scene. You can also set all the outputs to a fixed number of channels.

_Inspired by Strum's Patch Matrix, Bidoo's ACnE Mixer, and Fundamental Sequential Switch_

```
ඦ蔩 蔩 ඦ蔩槑ඦඦ        蔩 钧 钧     槑  ඦ
钧   钧钧蔩槑ඦ       ඦ  槑 蔩 蔩猤
 猤  槑钧猤钧      猤  蔩   ඦ钧     钧

ඦ蔩 蔩 ඦ蔩槑ඦඦ        蔩 钧 钧     槑  ඦ
钧   钧钧蔩槑ඦ       ඦ  槑 蔩 蔩猤
 猤  槑钧猤钧      猤  蔩   ඦ钧     钧

ඦ蔩 蔩 ඦ蔩槑ඦඦ        蔩 钧 钧     槑  ඦ
钧   钧钧蔩槑ඦ       ඦ  槑 蔩 蔩猤
 猤  槑钧猤钧      猤  蔩   ඦ钧     钧
```
