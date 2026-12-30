![Mely Porge panel](images/panels/computerscare-mely-porge.webp)

Process up to 16 channels of a polyphonic signal with a separate insert for each channel.

Say you have a 4 channel polyphonic signal, and you want to replace the 3rd channel with something else. Patch into the main input, set channel 3 to **Insert** and patch your "insert" signal into ch3.

The main attenuverter and offset apply to the main input. Set Polyphony to 1–16 or leave it on **A**. Auto uses the larger of the main input's channel count and the last patched or normalized insert. Plugging a cable into insert 12 will set the polyphony to at least 12 channels, in "auto" mode.

## Channels

Click a mode button to change what happens on that channel. Right-click the module and use **Set all to** if you want all 16 to be set to the same mode.

- **Add** adds the insert to the main signal.
- **Insert** replaces the main signal when the insert is patched. The offset works either way.
- **Crossfade** turns the attenuverter into a crossfader. Hard left is the main signal, hard right is the insert plus its offset.
- **VCA bipolar** uses the insert as gain. 10V gives you the original signal, -10V turns it upside down.
- **VCA unipolar** works the same way but negative gain gives you silence.
- **Minimum** takes the lower voltage.
- **Maximum** takes the higher voltage.
- **Compare** gives you 10V if the insert is higher than the main signal, otherwise 0V.

Except in Crossfade, the insert voltage is multiplied by its attenuverter, then the offset is added. Try **Minimum** with no insert and the offset at 3V. Anything above 3V gets chopped off. Now switch to **Compare** and you'll get a gate whenever the main signal is below 3V.

## Insert normalization

Turn on **Normalize polyphonic** and plug a 4 channel cable into insert 7. It feeds 7, 8, 9 and 10, right across the gap between the columns.

Now plug a mono cable into 8. With **Multiple inserts break normalization** off, 9 and 10 still get the last two channels of the first cable. Turn it on and the first cable stops at 7.

## Main Input Polyphonic Wrap Mode

Say you have 3 channels coming in (ABC) and set the output to 8 channels.

```
Standard   ABC00000
Cycle      ABCABCAB
Zero pad   ABC00000
Stall      ABCCCCCC
```

What's the difference between Standard and Zero pad? Try a mono input. Standard gives you `AAAAAAAA` and Zero pad gives you `A0000000`.

### Quirks

- Mely Porge doesn't clip output voltages.
