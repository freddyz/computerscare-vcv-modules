![Custom Blank Expander panel](images/panels/computerscare-blank-expander.webp)

Control GIF playback with clock and reset signals. Connect the expander to the left side of [Custom Blank](computerscare-blank.md).

## Inputs

- Clock controls GIF playback in three modes.
  - Sync follows a steady clock.
  - Scan selects a frame with 0–10 V CV. 0 V selects the first frame and 10 V selects the last.
  - Frame Advance steps forward one frame per pulse.
- Reset returns to the frame selected by Zero Offset.
- **Next** loads another image from the same folder. Hit the Next button or patch in a trigger. In Custom Blank's Slideshow Options you can choose the next file, the previous one, or a random one.

Try patching a slow triangle wave into the clock input in Scan mode. Your GIF will play forwards and backwards.

## Knobs

Zero Offset sets the first frame for reset, end of cycle and the ping-pong bounce point.

## Outputs

- EOC sends a trigger when the animation restarts.
- Frame sends a trigger each time the frame changes.
