// Generated from doc/manual/computerscare-blunch.md by
// scripts/generate-blunch-help.py.
// clang-format off
#pragma once
#include "../components/TerminalSettings.hpp"
inline computerscare::TerminalSetting blunchHelp() {
  using Entry = computerscare::TerminalSetting;
  Entry help; help.name="Help"; help.help="Reference and examples.";
  Entry overview; overview.name="Overview"; overview.help="Getting started."; overview.body="Blunch is a text-based clock and trigger sequencer. Write and edit patterns live for up to 16 independent clocks.\n\nA simple starter formula would be 109bpm, which will emit a 109bpm clock. It can get as complicated as you like, eg: 90bpm@3 120bpm@4 which emits 3 triggers at 90bpm, and then 4 at 120. {3hz|5hz}#4 will randomly choose between 3hz and 5hz each clock, and will emit an \"End-of-Block\" (EOB) trigger every 4 clocks.\n\n1. Connect out to a trigger or clock input.\n\n2. Select Ch 1 in the top-right channel selector.\n\n3. Write 120bpm and press Ctrl/Cmd+Enter to submit and start the line.\n\n4. Try [300 400]ms for alternating 300 ms and 400 ms intervals.\n\n5. Add another formula on a new line. With automatic Line advance, Blunch plays each line in turn and loops the page.\n\nThe Run button enables or disables playback.\n\n- Channel/page: one channel's complete set of formula lines.\n\n- Line: one formula, containing one or more clock blocks.\n\n- Block: a clock value with any repeats, rests, or other modifiers attached to it.\n\nWith automatic Block and Line advance enabled, Blunch finishes each block, continues through the line, and then moves to the next line. After the last line, the page repeats.";
  Entry controls; controls.name="Controls"; controls.help="Buttons, jacks, and keys.";
  { Entry page; page.name="Panel"; page.help="Knobs and buttons."; page.body="- Run: master playback enable.\n\n- Block / Line / Page: momentary reset buttons for the current block, line, or whole channel page. Their inputs perform the same resets.\n\n- Time: speeds up or slows down internal timing. Each +1 doubles the speed; each −1 halves it.\n\n- Seed goes from 0 (Random) to 10. Use a positive seed to get the same random choices again. $ uses even a zero or negative seed. ! is always random.\n\nEach channel picks up the new seed when you start or reset it, or when its seeded pattern repeats (including an enclosing # group). With Seed CV patched, Blunch waits 1 ms to read it. This gives a sequencer clocked by EOB, EOL or EOP a chance to get the next seed ready.\n\n- Polyphony: choose 1–16 output channels, or Auto. Auto extends to the highest channel with an activated formula. New modules default to Auto.\n\n- Edit/Set: switch between formula editing and Settings (F8).\n\nGate length\n\nAt 120 BPM you get a clock every half second. With Gate at 50% (the default), the gate is high for a quarter second. Change the tempo and the gate length changes with it.\n\n- Below 0 you get 1 ms triggers.\n\n- At 0 you get nothing.\n\n- At 100% consecutive gates can run together.\n\nChanges take effect on the next pulse. Rests stay low. EOB, EOL and EOP are always short triggers.\n\nFor external clocks Blunch uses the time between the last two pulses. Until it gets two pulses you get 1 ms triggers. A new pulse cuts the previous gate short."; controls.children.push_back(page); }
  { Entry page; page.name="Inputs"; page.help="Input ranges and behavior."; page.body="Run: In Gate mode, above 1 V permits playback; low pauses it. In Trigger toggle mode, rising edges toggle playback. Unpatched permits playback while Run is on.\n\nBlock / Line / Page: Mono triggers (channel 1); rising edges around 1 V reset the corresponding playback scope. Resets follow the Run/transport state.\n\nTime CV: Mono, channel 1. Adds to Time at 1 V/octave. Combined range is −5 to +5: 1/32× to 32× speed.\n\nSeed CV: Mono, channel 1. Adds one seed unit per volt to the knob. Zero or negative totals select fresh randomness for unprefixed blocks. $ uses the signed total as a seed; ! ignores it.\n\nGate length: Adds 10 percentage points per volt to Gate. Mono broadcasts; poly addresses matching channels. Negative totals produce triggers; zero is silent; positive totals give gates up to 100%.\n\nW / X / Y / Z: Clock: channel 1, rising edges around 1 V. Scan: 0–10 V sampled at advance boundaries; mono broadcasts, poly addresses matching channels.\n\nRun supports polyphony: a mono cable controls every active channel; poly channels control matching sequencer channels. Channels without a matching Run CV channel pause while that cable is connected. Turning the Run button off stops all channels regardless of its input."; controls.children.push_back(page); }
  { Entry page; page.name="Outputs"; page.help="Output signals."; page.body="All outputs use the selected polyphony, with one signal per sequencer channel.\n\nout: 10 V triggers (1 ms) or gates with adjustable length\n\nphase: A 0–10 V ramp showing position within the current clock interval\n\nEOB: End of Block: a 10 V trigger when playback moves to another block\n\nEOL: End of Line: a 10 V trigger when the current line completes\n\nEOP: End of Page: a 10 V trigger when the page wraps to its beginning\n\nFor an external clock, phase estimates the period from incoming edges. It needs two edges to establish a period and holds at 10 V if the clock stops. Playback highlights appear only for channels that are playing."; controls.children.push_back(page); }
  { Entry page; page.name="Keyboard shortcuts"; page.help="Keyboard controls."; page.body="F8 opens or closes Settings.\n\nHold backtick or F2 while Blunch is hovered or focused to show its shortcuts. Release to hide it. Editing is blocked while the popup is visible. Shift+backtick types ~, the rest operator.\n\nCtrl/Cmd+Enter: All: apply and start selected channels; channel view: submit and start focused line\n\nCtrl/Cmd+Shift+Enter: Stage the changed lines on the page\n\nF7: Cycle Draft / Next / Now\n\nEnter in All view: Stay in All view\n\nTab / Shift+Tab: Switch between All and channel view\n\nEsc: Cancel / return to All\n\nCtrl+[ / Ctrl+]: Previous / next channel\n\nCtrl/Cmd+,: Stop the selected channels\n\nCtrl+/: Toggle Run\n\nCtrl+.: Stop all\n\nCtrl/Cmd+Space: Apply Draft and start all, bypassing Wait\n\nThe transport/navigation shortcuts labeled Ctrl use the Control key on macOS too. Standard text editing uses the usual platform modifier."; controls.children.push_back(page); }
  Entry language; language.name="Language"; language.help="Formula examples to copy.";
  { Entry topic; topic.name="Clocks and units"; topic.help="Examples: clocks and units.";
    { Entry example; example.name="120bpm"; example.copyText="120bpm"; example.help="120 beats per minute: one pulse every 0.5 seconds"; topic.children.push_back(example); }
    { Entry example; example.name="2hz"; example.copyText="2hz"; example.help="Two pulses per second"; topic.children.push_back(example); }
    { Entry example; example.name="500ms"; example.copyText="500ms"; example.help="One pulse every 500 milliseconds"; topic.children.push_back(example); }
    { Entry example; example.name=".5s"; example.copyText=".5s"; example.help="One pulse every half second"; topic.children.push_back(example); }
    { Entry example; example.name="2min"; example.copyText="2min"; example.help="One pulse every two minutes"; topic.children.push_back(example); }
    { Entry example; example.name="1:30min"; example.copyText="1:30min"; example.help="A one-minute, thirty-second interval"; topic.children.push_back(example); }
    { Entry example; example.name="120"; example.copyText="120"; example.help="A number without a unit uses Default number unit"; topic.children.push_back(example); }
    language.children.push_back(topic); }
  { Entry topic; topic.name="Sequences"; topic.help="Examples: sequences.";
    { Entry example; example.name="300ms 400ms 500ms"; example.copyText="300ms 400ms 500ms"; example.help="Separate clock blocks with spaces or commas"; topic.children.push_back(example); }
    { Entry example; example.name="[300 400 500]ms"; example.copyText="[300 400 500]ms"; example.help="Brackets group a sequence and let its values share a unit"; topic.children.push_back(example); }
    language.children.push_back(topic); }
  { Entry topic; topic.name="Nested sequences"; topic.help="Examples: nested sequences.";
    { Entry example; example.name="(.5 .7 (.3 .4))s"; example.copyText="(.5 .7 (.3 .4))s"; example.help="Each item takes a turn. Inner sequences advance once per outer pass."; topic.children.push_back(example); }
    { Entry example; example.name="((1 2) (3 4 5))s"; example.copyText="((1 2) (3 4 5))s"; example.help="Each item takes a turn. Inner sequences advance once per outer pass."; topic.children.push_back(example); }
    language.children.push_back(topic); }
  { Entry topic; topic.name="Repeats"; topic.help="Examples: repeats.";
    { Entry example; example.name="120bpm@4"; example.copyText="120bpm@4"; example.help="Play four pulses at 120 BPM before advancing"; topic.children.push_back(example); }
    { Entry example; example.name="120bpm@2s"; example.copyText="120bpm@2s"; example.help="Keep this clock for two seconds"; topic.children.push_back(example); }
    { Entry example; example.name="120bpm@{2|4|8}"; example.copyText="120bpm@{2|4|8}"; example.help="Randomly choose a repeat count of 2, 4, or 8"; topic.children.push_back(example); }
    { Entry example; example.name="120bpm@(2 4)"; example.copyText="120bpm@(2 4)"; example.help="Alternate repeat counts of 2 and 4 on successive visits"; topic.children.push_back(example); }
    { Entry example; example.name="[300 400]ms@2"; example.copyText="[300 400]ms@2"; example.help="Repeat each value twice: 300, 300, 400, 400 ms"; topic.children.push_back(example); }
    { Entry example; example.name="120bpm@(2 (3 4))"; example.copyText="120bpm@(2 (3 4))"; example.help="Alternate repeat counts 2, 3, 2, 4 on successive visits"; topic.children.push_back(example); }
    { Entry example; example.name="[120 91 62]@[2 3]"; example.copyText="[120 91 62]@[2 3]"; example.help="Repeat each clock twice on the first pass, three times on the next"; topic.children.push_back(example); }
    language.children.push_back(topic); }
  { Entry topic; topic.name="Rests"; topic.help="Examples: rests.";
    { Entry example; example.name="500ms ~500ms"; example.copyText="500ms ~500ms"; example.help="Alternate a pulse with a silent interval; both take 500 ms."; topic.children.push_back(example); }
    language.children.push_back(topic); }
  { Entry topic; topic.name="Probability"; topic.help="Examples: probability.";
    { Entry example; example.name="120bpm?75"; example.copyText="120bpm?75"; example.help="75% chance of playing; otherwise rest for the same interval."; topic.children.push_back(example); }
    { Entry example; example.name="120bpm?75@4"; example.copyText="120bpm?75@4"; example.help="75% chance of playing each interval; otherwise rest. Repeat for four pulses."; topic.children.push_back(example); }
    language.children.push_back(topic); }
  { Entry topic; topic.name="Skip probability"; topic.help="Examples: skip probability.";
    { Entry example; example.name="120bpm??75"; example.copyText="120bpm??75"; example.help="75% chance of playing; otherwise skip immediately to the next block."; topic.children.push_back(example); }
    { Entry example; example.name="1s? 2s?"; example.copyText="1s? 2s?"; example.help="A failed ? rests for its interval; a failed ?? skips the block without waiting."; topic.children.push_back(example); }
    { Entry example; example.name="1s 2s??"; example.copyText="1s 2s??"; example.help="A failed ? rests for its interval; a failed ?? skips the block without waiting."; topic.children.push_back(example); }
    { Entry example; example.name="1s !2s??25"; example.copyText="1s !2s??25"; example.help="A failed ? rests for its interval; a failed ?? skips the block without waiting."; topic.children.push_back(example); }
    { Entry example; example.name="1s $2s??75"; example.copyText="1s $2s??75"; example.help="A failed ? rests for its interval; a failed ?? skips the block without waiting."; topic.children.push_back(example); }
    language.children.push_back(topic); }
  { Entry topic; topic.name="Choices and ranges"; topic.help="Examples: choices and ranges.";
    { Entry example; example.name="{90|120|150}bpm"; example.copyText="{90|120|150}bpm"; example.help="Randomly choose one of three tempos"; topic.children.push_back(example); }
    { Entry example; example.name="{90-150}bpm"; example.copyText="{90-150}bpm"; example.help="Randomly choose a value in the range"; topic.children.push_back(example); }
    { Entry example; example.name="{300ms|.5s|2hz}"; example.copyText="{300ms|.5s|2hz}"; example.help="Randomly choose between clocks with different units"; topic.children.push_back(example); }
    { Entry example; example.name="{2hz|~2hz}"; example.copyText="{2hz|~2hz}"; example.help="Randomly choose a clock or a rest"; topic.children.push_back(example); }
    language.children.push_back(topic); }
  { Entry topic; topic.name="Random mode"; topic.help="Examples: random mode.";
    { Entry example; example.name="${80|120|160}bpm"; example.copyText="${80|120|160}bpm"; example.help="Prefix $ always uses the signed Seed value. Prefix ! always uses fresh randomness."; topic.children.push_back(example); }
    { Entry example; example.name="${100-140}bpm"; example.copyText="${100-140}bpm"; example.help="Prefix $ always uses the signed Seed value. Prefix ! always uses fresh randomness."; topic.children.push_back(example); }
    { Entry example; example.name="$120bpm?50"; example.copyText="$120bpm?50"; example.help="Prefix $ always uses the signed Seed value. Prefix ! always uses fresh randomness."; topic.children.push_back(example); }
    { Entry example; example.name="!{80|120|160}bpm"; example.copyText="!{80|120|160}bpm"; example.help="Prefix $ always uses the signed Seed value. Prefix ! always uses fresh randomness."; topic.children.push_back(example); }
    { Entry example; example.name="!{100-140}bpm"; example.copyText="!{100-140}bpm"; example.help="Prefix $ always uses the signed Seed value. Prefix ! always uses fresh randomness."; topic.children.push_back(example); }
    { Entry example; example.name="!120bpm?50"; example.copyText="!120bpm?50"; example.help="Prefix $ always uses the signed Seed value. Prefix ! always uses fresh randomness."; topic.children.push_back(example); }
    { Entry example; example.name="$[120bpm?50 !{80|160}bpm]"; example.copyText="$[120bpm?50 !{80|160}bpm]"; example.help="An inner prefix overrides the group random mode."; topic.children.push_back(example); }
    language.children.push_back(topic); }
  { Entry topic; topic.name="Total length"; topic.help="Examples: total length.";
    { Entry example; example.name="120bpm#8"; example.copyText="120bpm#8"; example.help="Run for eight clock ticks"; topic.children.push_back(example); }
    { Entry example; example.name="[300 400]ms#4s"; example.copyText="[300 400]ms#4s"; example.help="Cycle this group for four seconds"; topic.children.push_back(example); }
    { Entry example; example.name="120bpm#4x"; example.copyText="120bpm#4x"; example.help="Run until four rising edges arrive at external clock X"; topic.children.push_back(example); }
    language.children.push_back(topic); }
  { Entry topic; topic.name="External clocks"; topic.help="Examples: external clocks.";
    { Entry example; example.name="x"; example.copyText="x"; example.help="follows external clock X"; topic.children.push_back(example); }
    { Entry example; example.name="x@4"; example.copyText="x@4"; example.help="stays on X for four pulses"; topic.children.push_back(example); }
    { Entry example; example.name="120bpm@4x"; example.copyText="120bpm@4x"; example.help="runs its internal clock until four X pulses have elapsed for the repeat"; topic.children.push_back(example); }
    { Entry example; example.name="[120 90]bpm#4x"; example.copyText="[120 90]bpm#4x"; example.help="cycles the group until four X pulses have elapsed in total"; topic.children.push_back(example); }
    language.children.push_back(topic); }
  help.children={overview,controls,language}; return help;
}
// clang-format on
