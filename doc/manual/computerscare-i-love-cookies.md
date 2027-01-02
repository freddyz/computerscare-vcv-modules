![I Love Cookies panel](images/panels/computerscare-i-love-cookies.webp)

Sequence signals and CV by typing a pattern of knob values, inputs and voltages. Because after all, don't we all love cookies?

Knobs are labeled with lowercase letters a-z. Inputs are labeled with uppercase letters A-Z. Type `abcd` in the top row and patch a clock into clk. You'll get the values of knobs a, b, c, and finally d. Then back to a.

You can program an exact voltage by enclosing it in angle brackets, eg. `<4.20>`.

Following a sequence with `@8` will loop it after 8 steps. 8 is not a special value, any number is allowed after the `@` symbol.

```
Input           Equivalent Input

a@3             aaa
ab@5            ababa
<1><0>@8        <1><0><1><0><1><0><1><0>
abcde@8         abcdeabc
abcdef@3        abc
```

## Randomization

Enclosing values (lowercase letter, uppercase letter, or exact voltage) in curly braces {} will randomly select one of the values with equal probability. For example, `{ab}` will choose either `a` or `b` at each clock step. `{g<2.55>}` will output either the value of knob `g` or `2.55` volts with equal probability. `{}` will choose one of the 26 knobs `a` thru `z`.

## Square Bracket Expansion

Enclosing comma-separated sequences with square brackets allows for even more complex patterns to be generated.

```
Input           Equivalent Input          Comment

[ab,c]@4        ababcccc                  4 steps of "ab", then 4 steps of "c"
[A,cde]@5       AAAAAcdecd                5 steps from input "A", then 5 steps of "cde"
```

## Parentheses

Say you want to play `abc`, then `abd`, then `abc` again. You can type `abcabd` or `ab(cd)`. Each time you get to the parentheses you play the next thing inside them.

```
ab(cde)   abcabdabe
(aB)(cd)  acBd
```

## Clock and reset

The global clock and reset go to all the rows. Plugging a clock into a row gives it its own clock. Same thing with reset. The EOC output goes high with the clock on the first step of the sequence.

## Right-click options

Right-click and choose a range under **Voltage** for knobs a-z. An exact voltage like `<4.20>` will still be 4.20V. Try **Wiggle Knobs** if you like the pattern but want it a little different. **Randomize Text Fields** writes new patterns.

All of the following are valid I Love Cookies programs:

```
<4.20>
{abc}
ab(cd)
def@10
[abc,de]@6
{}@8,arphald
```

```
 ┭ ۳┭┭  ۳۳┭┭ ┭  ┭  ┭┭┭  ┭۳┭۳۳┭
۳  ۳┭ ۳۳۳┭۳  ┭  ┭  ┭ ┭۳  ┭
┭┭   ┭۳ ┭ ┭ ┭ ┭┭   ۳۳۳┭۳ ۳┭┭  ۳ ┭۳ ۳

 ┭ ۳┭┭  ۳۳┭┭ ┭  ┭  ┭┭┭  ┭۳┭۳۳┭
۳  ۳┭ ۳۳۳┭۳  ┭  ┭  ┭ ┭۳  ┭
┭┭   ┭۳ ┭ ┭ ┭ ┭┭   ۳۳۳┭۳ ۳┭┭  ۳ ┭۳ ۳

 ┭ ۳┭┭  ۳۳┭┭ ┭  ┭  ┭┭┭  ┭۳┭۳۳┭
۳  ۳┭ ۳۳۳┭۳  ┭  ┭  ┭ ┭۳  ┭
┭┭   ┭۳ ┭ ┭ ┭ ┭┭   ۳۳۳┭۳ ۳┭┭  ۳ ┭۳ ۳
```
