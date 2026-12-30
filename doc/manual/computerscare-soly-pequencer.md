![Soly Pequencer panel](images/panels/computerscare-soly-pequencer.webp)

Step through the voltages of a polyphonic input. A polyphonic **Clock** can advance multiple sequences independently.

The panel's Clock and Reset buttons apply to every sequence.

**Poly Channels** sets the output count. At **A** (automatic), it uses the larger channel count from Clock and Reset when Clock is patched, or 16 when Clock is unpatched.

The number of steps is the number of channels coming in the main input. Patch in a 4 note chord and a clock and you have a 4 step arpeggiator. **EOC** goes high when the sequence comes back around to step 1.

Now patch in 2 clocks at different rates and set Poly Channels to 2. You've got 2 arpeggiators playing the same chord. If you ask for more sequences than you have clocks, the last clock runs the remaining sequences.
