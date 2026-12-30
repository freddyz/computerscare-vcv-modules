![Portaloof showing live Rack feedback](images/panels/portaloof-basic.webp)

Visual feedback Module. The effect is like plugging a video camera into a TV and then pointing the camera back at the TV.

Drag the right edge to make the screen bigger. Try turning **ROT** just a tiny bit. Now patch a slow LFO into **ROT** and turn the attenuverter up just a tiny bit.

## Sources and MIX

Drop a PNG, JPG or BMP onto Portaloof. That's Source 2. Turn **MIX** all the way to the right to see it, then back toward the middle to get some Rack in there too.

![Portaloof using an external image source](images/portaloof-external-image.webp)

Right-click **Sources** to change either source. You can use an image, the whole Rack window, a single module, or draw a rectangle in the rack or on the window. You can also clear either source.

With **Blend mode** set to **Crossfade** (the default), −1 is all Source 1, 0 is half and half, and +1 is all Source 2. 5 V added to the knob will take you from the middle to all the way right.

Also try Normal, Add, Subtract, Multiply, Screen, Overlay, Difference, Darken, Lighten and XOR. Try **Difference** with two slightly different views of the same patch.

### FREEZE

- **Button:** Off = continuous capture. On = freeze the current capture.
- **Gate input:** When connected, high voltage (`> 0.5 V`) forces Freeze on and low voltage forces continuous capture. The gate input overrides the button.

When Freeze turns on, Portaloof captures a new frame. With **Transform when frozen** off, the transform settings are captured at that moment. With it on, the frozen frame remains fixed but the knobs and CV continue to transform it live.

## Keyboard And Mouse Control

When the mouse is over Portaloof, press `Q` to toggle edit mode. The orange `Q` indicator shows that edit mode is on. Mouse controls only apply while the pointer is inside the module, and drag controls only start from the visual display area.

Press `A` while hovering Portaloof to cycle the mouse-control mapping:

| Mode                | Mouse drag X | Mouse drag Y | Mouse wheel |
| ------------------- | ------------ | ------------ | ----------- |
| Translate / Scale   | Translate X  | Translate Y  | Scale       |
| Axis Scale / Rotate | Scale X      | Scale Y      | Rotation    |

The small orange tabs in the panel show the active mouse mapping. Rack fine-control modifiers also apply: hold Cmd/Ctrl for slower changes, Shift for faster changes, and Cmd/Ctrl+Shift for very fine changes.

## Row Controls And CV

Each effect row has:

**toggle button** · **gate input** · **CV input** · **attenuverter** · **value knob**

The gate input overrides the toggle when connected:

- High (`> 0.5 V`) = row on
- Low = row off

The CV input modulates the value knob:

`final = knob + attenuverter * CV * CV scale`

Wrapped rows wrap around their range. Other rows clamp to their range.

| Row         | Knob range    | CV scale       | Final range / behavior                                 |
| ----------- | ------------- | -------------- | ------------------------------------------------------ |
| Scale       | `0.1..4.0`    | `0.3` per volt | Clamped `0.1..4.0`                                     |
| Scale X     | `-5..+5`      | `0.5` per volt | Clamped, then mapped exponentially; negative mirrors X |
| Scale Y     | `-5..+5`      | `0.5` per volt | Clamped, then mapped exponentially; negative mirrors Y |
| Rotation    | `-180..+180°` | `36°` per volt | Wrapped `-360..+360°`                                  |
| Kaleido     | `-12..+12`    | `1.1` per volt | Clamped `-12..+12`, integer steps                      |
| Translate X | `-1..+1`      | `0.1` per volt | Wrapped `-1..+1`                                       |
| Translate Y | `-1..+1`      | `0.1` per volt | Wrapped `-1..+1`                                       |
| Hue         | `-360..+360°` | `36°` per volt | Wrapped `-360..+360°`                                  |
| Color Warp  | `-1..+1`      | `0.1` per volt | Clamped `-1..+1`                                       |

## Geometry Rows

### SCALE

Uniformly zooms the image.

### SCL X / SCL Y

Scale an axis independently. Values near `0..1` give fine control; larger values expand exponentially up to `5x`. Negative values mirror the axis.

Scale, Scale X, and Scale Y multiply together.

### ROT

Rotates the image around the center of the display.

### KALI

Kaleidoscope mode. `0` is off. Positive values are Premium modes, which use flower rotational symmetry. Negative values are Classic modes, which use various 2- or 4-part kaleidoscopes.

![Portaloof kaleidoscope effect](images/portaloof-kaleid.webp)

### TRN X / TRN Y

Translate the image horizontally or vertically. Values are relative to the image width or display height.

The **Algorithm** right-click option chooses whether translation happens before or after the kaleidoscope:

- **Kaleid > Translate:** kaleidoscope first, then translate
- **Translate > Kaleid:** translate first, then kaleidoscope

## Color Rows

### HUE

Positive Hue rotates all colors together around the hue wheel. `0..+360°` is one complete smooth cycle and returns to no change at `+360°`.

Negative Hue uses a stronger cyclic color split. It moves through hue-wheel phases, boosts saturation and color contrast, and adds a smaller chromatic split. It is also cyclic: `0°` and `-360°` are neutral, with the strongest effect around the middle of the negative range.

### COLOR WARP

Applies a nonlinear color/tone transform.

- Positive values: posterize/crush-style contrast shaping
- Negative values: solarize toward inversion; full negative is an inverted image

![Portaloof color transforms](images/portaloof-colors.webp)

Right-click **Color Warp** and turn up **Fold Frequency** for more folds and wider separation of the colors.

## Display options

### Minimize UI

Hides everything but the screen. You can still resize it. Any cables you have patched will be bunched up in the lower left corner.

### Dim visuals with room

When enabled, Portaloof's visual feedback render follows Rack's room brightness setting. Lower room brightness darkens the generated visuals instead of leaving the screen at full brightness.

### Render as rack background

Renders Portaloof as a rack backdrop behind modules in addition to the module display. This resets to off when the module is initialized.

![Portaloof rendered as a full Rack background](images/portaloof-full-bg.webp)

### Full Rack BG

Options for rack-background mode.

**Empty module window:** Leaves the module display transparent while the background render is active.

**Backdrop Alpha:** Sets the opacity of the rack-background render.

### Visual

**Tile empty space:** Repeats the image to fill gaps created by rotation, scale, or translation.

**Maintain aspect ratio:** Preserves the source aspect ratio instead of stretching it to the display.

**Crop Rack Window Borders:** Crops the full Rack window source to Rack's interior area, excluding visible Rack window borders and scrollbars when possible.
