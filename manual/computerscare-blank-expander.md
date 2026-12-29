Control GIF playback with clock and reset signals. Connect the expander to the left side of [Custom Blank](computerscare-blank.md).

![Custom Blank Expander panel](images/computerscare-blank-expander.webp)

## Inputs

- Clock controls GIF playback in three modes.
  - Sync follows a steady clock.
  - Scan selects a frame with 0–10 V CV. 0 V selects the first frame and 10 V selects the last.
  - Frame Advance steps forward one frame per pulse.
- Reset returns to the first frame.

## Knobs

Zero Offset sets the first frame for reset, end of cycle and the ping-pong bounce point.

## Outputs

- EOC sends a trigger when the animation restarts.
- Frame sends a trigger each time the frame changes.
