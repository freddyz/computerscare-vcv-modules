![Computerscare Horse a Doodle Doo](images/panels/horse-a-doodle-doo.jpg)

Trigger & CV sequencer with a mantra: turn one knob, get an interesting sequence. Horse a Doodle Doo is not random. The same parameter values will always produce the same trigger & CV sequence

## Pattern:

Selects a unique trigger & CV sequence. Small changes in the pattern value lead to large changes in the trigger & CV sequences. Enable tooltips to see a visualization of each poly channel sequence and current active step.

![Horse a Doodle Doo pattern tooltip](images/horse-pattern-tooltip.jpg)

### Pattern Spread:

How much the pattern changes through the polyphony. At 0% all channels start with the same pattern number. You can still get very different sequences by spreading out the lengths or densities, or plugging in polyphonic CV.

![Horse a Doodle Doo pattern spread tooltip](images/horse-pattern-spread-tooltip.jpg)

## Length:

Select how many steps are in the sequence, from 2 to 64.

## Length Spread:

How the length of each polyphonic channel's sequence is "spread out" across all channels. If this is set positive, higher poly channels will have more steps. If this is set negative, higher poly channels will have fewer steps down to a minimum of 2 steps. If set to 0%, all poly channels will have the same number of steps. Enable tooltips to see the calculated length of each poly channel.

![Horse a Doodle Doo steps spread tooltip](images/horse-steps-spread-tooltip.jpg)

## Density:

Control how dense the trigger & CV sequence is. Setting this to 0% will output no triggers and the CV will never change. 100% will output a trigger on every clock step and the CV will likely change each step

## Density Spread:

How the density changes across the poly channels. If this is set positive, higher poly channels will have higher density, eventually reaching a channel with 100% density meaning every step outputs a trigger. If this is set negative, higher poly channels will have lower density (eventually reaching 0%, meaning that channel's sequence will never output triggers or change CV). If set to 0%, all poly channels will have the same density. Enable tooltips to see the calculated density value for each poly channel.

![Horse a Doodle Doo density spread tooltip](images/horse-density-spread-tooltip.jpg)

Pattern, Length and Density each have a CV input and attenuverter. Try patching a polyphonic signal into Length CV. With the attenuverter all the way up, 1V adds one step.

## Clock, reset and polyphony

Patch a clock into **clk**. Changes to the pattern, length and density normally wait until the sequence comes around again. To hear your changes sooner, hit reset. The next clock plays step 1.

**EOC** goes high on the first step of the next cycle. So if you set Length to 7 and Density to 0%, you still have a perfectly good divide-by-7 clock.

Set the number of poly channels with the polyphony knob. At **A** it takes the largest channel count from Clock, Pattern, Length and Density. A mono clock advances all channels together.

## Modes of operation (mode knob, or right click menu):

- Independent: Each channel plays its own pulse & CV sequence
- All channels triggered by Ch. 1 sequence: Every channel plays channel 1's rhythm with its own CV sequence.
- Trigger Cascade: Each channel is triggered by the previous channel's trigger sequence
- EOC Cascade: Each channel is triggered by the previous channel's EOC

Enable tooltips and hover over the main "pattern" knob for a visualization of how these different modes work

![Horse a Doodle Doo Right click options](images/horse-right-click.webp)

## Right-click options

**CV 1 Configuration** and **CV 2 Configuration** each have their own Scale, Offset and Variation. For instance, patch CV 1 to the pitch of an oscillator and CV 2 to the cutoff of a filter. If you like the melody but want the filter to do something else, change CV2 Variation. The melody and the rhythm stay the same.

**Gate Output Mode** lets you pass the incoming clock through on each hit, or use **Variable gates**. In the first case a short trigger in gives you a short trigger out. In the second, Horse makes up a pattern of gate lengths based on the time until the next hit.

Under **Gate Length Configuration**, try turning Scaling all the way down and setting Minimum to 0.5. Each gate will last about half the time until the next hit. Turn Scaling back up for different lengths. Variation changes the pattern of lengths without changing which steps fire.

**Persist current step on save** saves the current position of each polyphonic sequence with the patch.
