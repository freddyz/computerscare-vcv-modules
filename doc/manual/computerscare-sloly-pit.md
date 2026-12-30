![Sloly Pit panel](images/panels/computerscare-sloly-pit.webp)

Polyphonic utility for splitting a polyphonic input into multiple mono or polyphonic outputs

## Routing modes

Click the mode button or right-click and choose **Routing Mode**.

**Single** is a regular polyphonic splitter. Channel 1 comes out of jack 1, channel 2 out of jack 2, etc.

**Dynamic Below** splits the input wherever you plug in an output cable. Say you have 8 channels coming in and cables in outputs 1, 4 and 6.

```
1   123
4   45
6   678
```

Pull out cable 4. Now the first output has channels 1 through 5.

![Sloly Pit Dynamic Below routing](images/sloly-pit-below.webp)

**Dynamic Above** works the other way around. To get the same three groups, plug the cables into 3, 5 and 8.

![Sloly Pit Dynamic Above routing](images/sloly-pit-above.webp)

## Custom

![Sloly Pit Custom routing](images/sloly-pit-custom.webp)

Make up your own routing for each of the 16 outputs. Click a row to edit it. Click a yellow box to change an input channel, or **[+]** to add one. Choose **(end here)** to shorten the list.

Right-click an output label to type in a route. Each character is one channel. 1–9 are what you'd expect, 0 is channel 10, a through f are channels 11 through 16. A dash leaves a blank (0V).

```
4321    First 4 channels, backwards
1111    Four copies of channel 1
1-3-    Channels 1 and 3 with blanks in between
0af     Channels 10, 11 and 16
```

Right-click and use **Set Custom Routing to** to copy Single, Dynamic Below or Dynamic Above into Custom. This is handy if you almost like what Dynamic Below is doing. Copy it, switch to Custom and change the one thing you don't like. The dynamic options use the cables plugged in right now, so with no output cables you'll get 16 empty routes.

## Randomization

Switch to Custom first. A mono trigger in the randomize input does the same thing as Rack's Randomize. With a polyphonic trigger, channel 3 randomizes output 3, etc.

Right-click to set the rules.

- **Input Pool** picks from the channels coming in, or all 16.
- **Replacement** allows repeats, prevents repeats, or shuffles the channels already in each route.
- **Channel Count** keeps each route's length, picks a random length, matches the input count, or sets a fixed length.
- **Output Targets** picks all outputs or just the ones with cables.
