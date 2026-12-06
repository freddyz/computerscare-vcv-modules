#include <osdialog.h>

#include <atomic>
#include <cstring>
#include <mutex>
#include <sstream>

#include "Computerscare.hpp"
#include "ComputerscareMeter.hpp"
#include "Phlooper/Block.hpp"
#include "Phlooper/BrowserPreview.hpp"
#include "Phlooper/Dropdown.hpp"
#include "Phlooper/Engine.hpp"
#include "Phlooper/Expansion.hpp"
#include "Phlooper/RecordClock.hpp"
#include "Phlooper/Storage.hpp"
#include "Phlooper/Wav.hpp"
#include "Phlooper/Waveform.hpp"
#include "Phlooper/Zoom.hpp"
#include "components/VisualPanelMode.hpp"

struct PhlooperRecordMixQuantity : ParamQuantity {
  std::string getDisplayValueString() override;
  std::string getUnit() override { return ""; }
};
struct PhlooperOutputMixQuantity : ParamQuantity {
  std::string getDisplayValueString() override {
    float loop = getValue() * 100.f;
    return string::f("%.0f%% loop / %.0f%% input", loop, 100.f - loop);
  }
  std::string getUnit() override { return ""; }
};

struct PhlooperClockQuantity : ParamQuantity {
  std::string getDisplayValueString() override {
    int setting = int(std::round(getValue()));
    return string::f("%s%d", setting < 0 ? "÷" : "×",
                     phlooper::RecordClock::factor(setting));
  }
};
struct PhlooperClockKnob : SmallKnob {
  PhlooperClockKnob() {
    shadow->opacity = 0.f;
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-clock-muldivider.svg")));
    snap = true;
  }
};
struct PhlooperGainQuantity : ParamQuantity {
  float getDisplayValue() override {
    return 20.f * std::log10(std::max(.0001f, getValue()));
  }
  void setDisplayValue(float db) override {
    setValue(db <= -80.f ? 0.f : std::pow(10.f, db / 20.f));
  }
  std::string getDisplayValueString() override {
    return getValue() == 0.f ? "−∞" : string::f("%+.1f", getDisplayValue());
  }
};

struct PhlooperLengthQuantity : ParamQuantity {
  float getDisplayValue() override;
  void setDisplayValueString(std::string text) override;
  void setDisplayValue(float value) override;
  std::string getDisplayValueString() override;
  std::string getUnit() override;
  std::string getDescription() override;
};

struct PhlooperOffsetQuantity : ParamQuantity {
  float getDisplayValue() override;
  void setDisplayValue(float value) override;
  std::string getDisplayValueString() override;
  std::string getUnit() override;
};

struct ComputerscarePhlooper : Module {
  bool compactUi = false;
  enum Param {
    START,
    LENGTH,
    OFFSET,
    REC_MIX,
    MIX,
    COUNT,
    MODE,
    OVERDUB,
    RECORD,
    ERASE,
    RESTART,
    SPEED,
    STOP,
    HOLD,
    LOOP_MUTE,
    LOOP_SOLO = LOOP_MUTE + 16,
    LOOP_PAUSE = LOOP_SOLO + 16,
    INPUT_GAIN = LOOP_PAUSE + 16,
    OUTPUT_GAIN,
    LOOP_DIRECTION,
    UNUSED_VISUAL_MODE = LOOP_DIRECTION + 16,
    SHOW_TRANSPORT,
    ZOOM,
    OUTPUT_MODE,
    UNUSED_INPUT_VCA,
    MUTE,
    ONE_SHOT,
    ALIGN_END,
    CUSTOM_START,
    CUSTOM_LENGTH = CUSTOM_START + 16,
    CUSTOM_ACTIVE = CUSTOM_LENGTH + 16,
    CLOCK_RATIO = CUSTOM_ACTIVE + 16,
    EXPANSION,
    SPEED_OFFSET_CURVE,
    PARAMS
  };
  enum Input {
    LEFT,
    RIGHT,
    REC_GATE,
    ERASE_GATE,
    RESTART_TRIG,
    MUTE_GATE,
    STOP_GATE,
    START_CV,
    LENGTH_CV,
    OFFSET_CV,
    HOLD_GATE,
    SPEED_CV,
    REC_MIX_CV,
    OUT_MIX_CV,
    VCA_CV,
    WRITE_CLOCK,
    INPUTS
  };
  enum Output { OUT_L, OUT_R, EOC, PHASE, OUTPUTS };
  enum Light { RECORD_LIGHT, LIGHTS };
  phlooper::Engine loop;
  phlooper::RecordClock writeClock;
  std::atomic<float> recordedBeatFrames{0.f};
  std::atomic<unsigned> queuedRecord{0}, queuedErase{0};
  std::array<std::atomic<float>, 2048> clockMarks{};
  std::atomic<unsigned> clockMarkCount{0};
  std::array<std::atomic<uint64_t>, 16> beatLengthVisual{};

  ComputerscareMeterSignal inputMeter, outputMeter;
  float inputGain = 1.f, outputGain = 1.f;
  // This mutex protects the published snapshot and prepared commands only.
  // Playback never waits for it and never gives up a sample when it is held.
  std::mutex storage;
  struct StorageSnapshot : phlooper::EngineState {
    std::array<phlooper::AudioBuffer, 16> audio;
    int created = 0;
    uint64_t version = 0;
  } storageSnapshot;
  struct StorageTransfer {
    std::array<phlooper::AudioBuffer, 16> audio;
    std::array<bool, 16> stereo{};
    int first = 0, count = 0, size = 0;
    uint64_t version = 0;
    bool replace = false;
  };
  std::unique_ptr<StorageTransfer> pendingStorage, retiredStorage;
  uint64_t storageVersion = 0;
  std::atomic<bool> storageAttached{false};
  bool offlineStorage() const {
    return !storageAttached.load(std::memory_order_acquire);
  }
  void updateStorageSnapshot() {
    static_cast<phlooper::EngineState&>(storageSnapshot) = loop;
    storageSnapshot.audio = loop.audio;
    storageSnapshot.created = createdLoops.load();
    storageSnapshot.version = storageVersion;
  }
  StorageSnapshot readStorageSnapshot() {
    std::lock_guard<std::mutex> guard(storage);
    // Standalone previews/tests have no engine callbacks to publish state.
    if (offlineStorage()) updateStorageSnapshot();
    return storageSnapshot;
  }
  void applyStorageTransfer() {
    if (!pendingStorage) return;
    auto& change = *pendingStorage;
    if (change.replace ||
        (change.version == storageVersion && change.size == loop.size &&
         !loop.initial && change.first == createdLoops.load())) {
      for (int i = change.first; i < (change.replace ? 16 : change.count);
           ++i) {
        std::swap(loop.audio[i], change.audio[i]);
        loop.stereo[i] = change.stereo[i];
      }
      createdLoops = change.count;
      if (change.replace) {
        ++storageVersion;
        clearCustomRegions();
        loop.size = change.size;
        writeClock = {};
        clockMarkCount.store(0);
        recordedBeatFrames.store(0.f);
        loop.initial = false;
        loop.resetHeads();
        for (auto& length : beatLengthVisual) length = packRange({-1.f, 1.f});
        loadRegionSettleTime = .002f;
        params[RECORD].setValue(0.f);
        frames = loop.size;
      }
    }
    // The UI releases displaced buffers, never the audio callback.
    retiredStorage.swap(pendingStorage);
    updateStorageSnapshot();
  }
  void queueStorageTransfer(std::unique_ptr<StorageTransfer> change) {
    bool offline = offlineStorage();
    std::lock_guard<std::mutex> guard(storage);
    retiredStorage.reset();
    pendingStorage = std::move(change);
    if (offline) {
      applyStorageTransfer();
      updateStorageSnapshot();
    }
  }
  void collectRetiredStorage() {
    std::unique_ptr<StorageTransfer> retired;
    {
      std::lock_guard<std::mutex> guard(storage);
      retired.swap(retiredStorage);
    }
  }
  std::atomic<int> createdLoops{0};
  std::atomic<int> frames{0};
  std::array<std::atomic<float>, 16> positions{}, starts{}, ends{};
  struct WaveformVisual {
    std::array<std::atomic<float>, phlooper::waveformBins> low{}, high{};
    std::array<std::atomic<uint64_t>, phlooper::waveformBins> range{};
  };
  std::array<WaveformVisual, 16> waveform{};
  unsigned waveformDivider = 0;
  int waveformCursor = 0;
  std::atomic<uint64_t> waveformRange{0};
  uint64_t waveformSamplingRange = 0;
  static uint64_t packRange(phlooper::TimeRange range) {
    static_assert(sizeof(range) == sizeof(uint64_t), "range packing size");
    uint64_t bits;
    std::memcpy(&bits, &range, sizeof(bits));
    return bits;
  }
  static phlooper::TimeRange unpackRange(uint64_t bits) {
    phlooper::TimeRange range;
    std::memcpy(&range, &bits, sizeof(bits));
    return range;
  }

  std::atomic<bool> recording{false}, initialRecording{false},
      speedHoldVisual{false};
  std::atomic<unsigned> recordVisual{0}, eraseVisual{0};
  struct WriteVisual {
    std::atomic<float> from{0}, extent{0}, base{0}, period{1};
    std::atomic<int> kind{0};
  };
  std::array<WriteVisual, 16> writeVisual{};
  std::atomic<bool> resetRequest{false};
  std::atomic<bool> initializeRequest{false};
  unsigned visualDivider = 0;
  float loadRegionSettleTime = 0.f;
  bool firstGate = false;
  dsp::SchmittTrigger restartButton;
  std::array<dsp::SchmittTrigger, 16> retrigger;
  std::array<dsp::PulseGenerator, 16> endPulse;
  std::array<std::atomic<unsigned>, 16> startBlink{};
  std::string error;
  ComputerscarePhlooper() {
    config(PARAMS, INPUTS, OUTPUTS, LIGHTS);
    waveformRange = packRange({});
    for (auto& length : beatLengthVisual) length = packRange({-1.f, 1.f});
    configSwitch(OUTPUT_MODE, 0, 1, 0, "Output mode", {"Mix", "Polyphonic"});
    configSwitch(ALIGN_END, 0, 1, 0, "Region alignment", {"Starts", "Ends"});
    configSwitch(ONE_SHOT, 0, 1, 0, "One-shot", {"Looping", "One-shot"});
    configSwitch(MUTE, 0.f, 1.f, 0.f, "Mute all loops", {"Playing", "Muted"});
    configSwitch(ZOOM, 0, 1, 0, "Zoom", {"Full recording", "Fit loops"});
    configParam<PhlooperGainQuantity>(INPUT_GAIN, 0.f, 7.94328235f, 1.f,
                                      "Input gain", " dB");
    configParam<PhlooperGainQuantity>(OUTPUT_GAIN, 0.f, 7.94328235f, 1.f,
                                      "Output gain", " dB");
    configParam(START, 0, 1, 0, "Start", "%", 0, 100);
    configParam<PhlooperLengthQuantity>(LENGTH, .001, 1, 1, "Length", "%", 0,
                                        100);
    configParam(SPEED, -2.f, 2.f, 0.f, "Overall playback speed", "×", 2.f);
    configParam<PhlooperOffsetQuantity>(OFFSET, -20, 20, -1, "Phase offset");
    configParam<PhlooperRecordMixQuantity>(REC_MIX, 0, 1, .5, "Record mix", "%",
                                           0, 100);
    configParam<PhlooperOutputMixQuantity>(MIX, 0, 1, 1, "Output mix", "%", 0,
                                           100);
    configSwitch(EXPANSION, 0, 3, 1, "Loop expansion",
                 {"Normal", "Cycle", "Zero", "Stall"});
    getParamQuantity(EXPANSION)->randomizeEnabled = false;
    configParam(COUNT, 1, 16, 2, "Active loops")->snapEnabled = true;
    configSwitch(MODE, 0, 3, 1, "Phase mode",
                 {"Length (ms)", "Length (%)", "Speed (%)", "Beats"});
    configSwitch(SHOW_TRANSPORT, 0, 1, 1, "Per-channel controls",
                 {"Hidden", "Visible"});
    configSwitch(SPEED_OFFSET_CURVE, 0, 1, 0, "Speed offset curve",
                 {"Linear", "Multiplicative"});
    getParamQuantity(SPEED_OFFSET_CURVE)->randomizeEnabled = false;
    configSwitch(OVERDUB, 0, 1, 0, "Overdub", {"Blend", "Add"});
    configSwitch(RECORD, 0.f, 1.f, 0.f, "Record all", {"Off", "Recording"});
    configLight(RECORD_LIGHT, "Recording");
    configParam<PhlooperClockQuantity>(CLOCK_RATIO, -7, 7, 0,
                                       "Record / erase clock")
        ->snapEnabled = true;
    getParamQuantity(CLOCK_RATIO)->randomizeEnabled = false;
    configButton(ERASE, "Erase all while held");
    configButton(RESTART, "Restart all");
    configSwitch(HOLD, 0.f, 1.f, 0.f, "Hold phase", {"Drifting", "Held"});
    for (int i = 0; i < 16; ++i) {
      configParam(CUSTOM_START + i, -60000.f, 60000.f, 0.f,
                  string::f("Loop %d custom start", i + 1));
      configParam(CUSTOM_LENGTH + i, -60000.f, 60000.f, 0.f,
                  string::f("Loop %d custom length", i + 1));
      configSwitch(CUSTOM_ACTIVE + i, 0.f, 1.f, 0.f,
                   string::f("Loop %d custom region", i + 1));
      for (int base : {CUSTOM_START, CUSTOM_LENGTH, CUSTOM_ACTIVE})
        getParamQuantity(base + i)->randomizeEnabled = false;
      configSwitch(LOOP_DIRECTION + i, 0.f, 3.f, 0.f,
                   string::f("Loop %d direction", i + 1),
                   {"Forward", "Reverse", "Forward then reverse",
                    "Reverse then forward"});
      configSwitch(LOOP_MUTE + i, 0.f, 1.f, 0.f,
                   string::f("Loop %d mute", i + 1), {"Off", "Muted"});
      configSwitch(LOOP_SOLO + i, 0.f, 1.f, 0.f,
                   string::f("Loop %d solo", i + 1), {"Off", "Solo"});
      configSwitch(LOOP_PAUSE + i, 0.f, 1.f, 0.f,
                   string::f("Loop %d pause", i + 1), {"Playing", "Paused"});
    }
    configSwitch(STOP, 0.f, 1.f, 0.f, "Stop all loops", {"Playing", "Stopped"});
    for (int param : {ONE_SHOT, SHOW_TRANSPORT, ZOOM, MIX, COUNT})
      getParamQuantity(param)->randomizeEnabled = false;
    const int shortcutParams[] = {STOP,    MUTE, HOLD,           RECORD, ERASE,
                                  RESTART, ZOOM, SHOW_TRANSPORT, MIX};
    const char* shortcutHints[] = {"[space]", "[m]",        "[h]",
                                   "[r]",     "[e] (hold)", "[t]",
                                   "[z]",     "[c]",        "[w] (hold)"};
    for (int i = 0; i < 9; ++i)
      getParamQuantity(shortcutParams[i])->description = shortcutHints[i];
    const char* names[] = {
        "Audio left / mono",   "Audio right",      "Record gates",
        "Erase gates",         "Restart triggers", "Mute gates",
        "Stop gates",          "Start CV",         "Length CV",
        "Offset CV",           "Hold phase gate",  "Overall speed CV",
        "Record mix CV",       "Output mix CV",    "Input VCA CV",
        "Record / erase clock"};
    static_assert(sizeof(names) / sizeof(names[0]) == INPUTS,
                  "Every input needs a name");
    for (int i = 0; i < INPUTS; ++i) configInput(i, names[i]);
    configOutput(PHASE, "Loop phase (0–10 V)");
    configOutput(EOC, "End of loop triggers");
    configOutput(OUT_L, "Left");
    configOutput(OUT_R, "Right");
    configBypass(LEFT, OUT_L);
    configBypass(RIGHT, OUT_R);
  }
  bool regionPolyControlled() {
    return inputs[START_CV].getChannels() > 1 ||
           inputs[LENGTH_CV].getChannels() > 1 ||
           inputs[OFFSET_CV].getChannels() > 1;
  }
  bool customRegion(int voice) {
    return params[CUSTOM_ACTIVE + voice].getValue() > .5f &&
           !regionPolyControlled();
  }
  void clearCustomRegions() {
    for (int i = CUSTOM_START; i < CLOCK_RATIO; ++i) params[i].setValue(0.f);
  }
  float resolvedLength(int voice, float raw) {
    if (params[MODE].getValue() != 3.f) return raw;
    int channels = inputs[LENGTH_CV].getChannels();
    int source = channels <= 1 || voice >= channels ? 0 : voice;
    auto saved =
        unpackRange(beatLengthVisual[source].load(std::memory_order_relaxed));
    if (saved.start == raw) return saved.end;
    return phlooper::snapBeatRegion(
        raw, frames.load(), recordedBeatFrames.load(),
        std::abs(phlooper::beatValue(params[OFFSET].getValue())), .001f);
  }
  float snappedMainValue(int param) {
    return param == LENGTH ? resolvedLength(0, params[param].getValue())
                           : params[param].getValue();
  }
  float offsetFor(int voice, int mode, bool hold) {
    auto& input = inputs[OFFSET_CV];
    return phlooper::controlOffset(
        voice, mode, hold, params[OFFSET].getValue(), input.getChannels(),
        input.getVoltage(input.getChannels() == 1 ? 0 : voice),
        params[SPEED_OFFSET_CURVE].getValue() > .5f);
  }
  unsigned gates(int port) {
    unsigned mask = 0;
    int channels = inputs[port].getChannels();
    if (channels == 1) return inputs[port].getVoltage() >= 1.f ? 65535u : 0u;
    for (int i = 0; i < std::min(16, channels); ++i) {
      // A one-channel control addresses all loops; poly channels address
      // individually.
      float v = inputs[port].getChannels() == 1 ? inputs[port].getVoltage()
                                                : inputs[port].getVoltage(i);
      if (v >= 1.f) mask |= 1u << i;
    }
    return mask;
  }
  void process(const ProcessArgs& args) override {
    float gainSlew = std::min(1.f, args.sampleTime / .005f);
    inputGain += (params[INPUT_GAIN].getValue() - inputGain) * gainSlew;
    outputGain += (params[OUTPUT_GAIN].getValue() - outputGain) * gainSlew;
    std::array<phlooper::Frame, phlooper::voices> channelInputs{};
    phlooper::Frame input, inputMeterFrame;
    int inputCount = clamp(int(params[COUNT].getValue()), 1, 16);
    outputs[PHASE].setChannels(inputCount);
    for (int i = 0; i < phlooper::voices; ++i) {
      auto voltage = [&](int port) {
        return inputs[port].getVoltage(inputs[port].getChannels() == 1 ? 0 : i);
      };
      float vca = inputs[VCA_CV].isConnected()
                      ? clamp(voltage(VCA_CV) / 10.f, 0.f, 1.f)
                      : 1.f;
      channelInputs[i].l = voltage(LEFT) * inputGain * vca;
      channelInputs[i].r = inputs[RIGHT].isConnected()
                               ? voltage(RIGHT) * inputGain * vca
                               : channelInputs[i].l;
      if (i < inputCount) {
        inputMeterFrame.l =
            std::max(inputMeterFrame.l, std::fabs(channelInputs[i].l));
        inputMeterFrame.r =
            std::max(inputMeterFrame.r, std::fabs(channelInputs[i].r));
        input.l += channelInputs[i].l / inputCount;
        input.r += channelInputs[i].r / inputCount;
      }
    }
    inputMeter.process(inputMeterFrame.l, inputMeterFrame.r, args.sampleTime);
    {
      std::unique_lock<std::mutex> lock(storage, std::try_to_lock);
      if (lock.owns_lock()) applyStorageTransfer();
    }
    if (initializeRequest.exchange(false)) {
      // Initialize resets controls/transport; only Clear recording removes
      // audio.
      if (loop.initial) loop.finish();
      firstGate = false;
      writeClock = {};
      queuedRecord.store(0);
      queuedErase.store(0);
      loop.resetHeads();
      clearCustomRegions();
      for (auto& length : beatLengthVisual) length = packRange({-1.f, 1.f});
      frames = loop.size;
    }
    if (resetRequest.exchange(false)) {
      ++storageVersion;
      params[START].setValue(0.f);
      params[LENGTH].setValue(1.f);
      clearCustomRegions();
      loop.resetHeads();
      for (auto& length : beatLengthVisual) length = packRange({-1.f, 1.f});
      loop.size = 0;
      createdLoops = 0;
      loop.initial = false;
      writeClock = {};
      clockMarkCount.store(0);
      recordedBeatFrames.store(0.f);
      params[RECORD].setValue(0.f);
      frames = 0;
    }
    unsigned rec =
        gates(REC_GATE) | (params[RECORD].getValue() > .5f ? 65535u : 0u);
    unsigned wantedErase =
        gates(ERASE_GATE) | (params[ERASE].getValue() > .5f ? 65535u : 0u);
    bool clockTick = writeClock.process(
        inputs[WRITE_CLOCK].isConnected(), inputs[WRITE_CLOCK].getVoltage(),
        args.sampleTime, int(std::round(params[CLOCK_RATIO].getValue())), rec,
        wantedErase);
    queuedRecord.store(rec ^ writeClock.record);
    queuedErase.store(wantedErase ^ writeClock.erase);
    rec = writeClock.record;
    if ((rec || loop.initial) && clockTick && writeClock.period > 0 &&
        (recordedBeatFrames.load() <= 0.f ||
         (loop.initial && clockMarkCount.load() <= 1))) {
      int setting = int(std::round(params[CLOCK_RATIO].getValue()));
      double multiplier = setting < 0
                              ? phlooper::RecordClock::factor(setting)
                              : 1. / phlooper::RecordClock::factor(setting);
      recordedBeatFrames.store(
          float(writeClock.period * phlooper::rate * multiplier));
    }
    if (!loop.size && !loop.initial && rec) {
      clockMarkCount.store(0);
      ++storageVersion;
      loop.begin(inputs[RIGHT].isConnected());
      createdLoops = inputCount;
      firstGate = true;
    }
    if (loop.initial && !rec && firstGate) {
      loop.finish();
      firstGate = false;
    }
    unsigned restart = 0;
    bool all = restartButton.process(params[RESTART].getValue());
    for (int i = 0; i < 16; ++i) {
      float v = inputs[RESTART_TRIG].getChannels() == 1
                    ? inputs[RESTART_TRIG].getVoltage()
                    : inputs[RESTART_TRIG].getVoltage(i);
      if (retrigger[i].process(v) || all) restart |= 1u << i;
    }
    phlooper::Settings s;
    s.count = clamp(int(params[COUNT].getValue()), 1, 16);
    if (loop.size && !loop.initial && createdLoops.load() > 0)
      s.count = std::min(s.count, createdLoops.load());
    s.mode = int(params[MODE].getValue());
    s.multiplicativeOffset = params[SPEED_OFFSET_CURVE].getValue() > .5f;
    s.beatFrames = recordedBeatFrames.load();
    s.beatQuantum = std::abs(phlooper::beatValue(params[OFFSET].getValue()));
    s.beatOrigin = clockMarkCount.load() ? clockMarks[0].load() : 0.f;
    s.overdub = int(params[OVERDUB].getValue());
    s.start = params[START].getValue();
    s.length = params[LENGTH].getValue();
    s.sharedLength = inputs[LENGTH_CV].getChannels() <= 1;
    for (int i = 0; i < phlooper::voices; ++i) {
      auto cv = [&](int port) {
        return inputs[port].getChannels() == 1 ? inputs[port].getVoltage()
                                               : inputs[port].getVoltage(i);
      };
      if (inputs[START_CV].getChannels() == 1 ||
          i < inputs[START_CV].getChannels()) {
        s.startMask |= 1u << i;
        s.starts[i] = clamp(s.start + cv(START_CV) / 10.f, 0.f, 1.f);
      }
      if (inputs[LENGTH_CV].getChannels() == 1 ||
          i < inputs[LENGTH_CV].getChannels()) {
        s.lengthMask |= 1u << i;
        s.lengths[i] = clamp(s.length + cv(LENGTH_CV) / 10.f, .001f, 1.f);
      }
    }
    s.offset = params[OFFSET].getValue() * (s.mode == 0 ? 5.f : 1.f);
    for (int i = 0; i < 16; ++i) {
      s.offsetMask |= 1u << i;
      s.offsets[i] = offsetFor(i, s.mode, false);
      if (customRegion(i)) {
        s.customMask |= 1u << i;
        s.customStarts[i] = params[CUSTOM_START + i].getValue();
        s.customLengths[i] = params[CUSTOM_LENGTH + i].getValue();
      }
    }
    s.recordMix = clamp(
        params[REC_MIX].getValue() + inputs[REC_MIX_CV].getVoltage() / 10.f,
        0.f, 1.f);
    s.mix =
        clamp(params[MIX].getValue() + inputs[OUT_MIX_CV].getVoltage() / 10.f,
              0.f, 1.f);
    auto& speedCv = inputs[SPEED_CV];
    s.speed = std::pow(
        2.f,
        clamp(params[SPEED].getValue() +
                  (speedCv.getChannels() == 1 ? speedCv.getVoltage() : 0.f),
              -2.f, 2.f));
    if (speedCv.getChannels() > 1) {
      s.speedMask = 65535u;
      for (int i = 0; i < 16; ++i)
        s.speeds[i] = std::pow(
            2.f,
            clamp(params[SPEED].getValue() +
                      (i < speedCv.getChannels() ? speedCv.getVoltage(i) : 0.f),
                  -2.f, 2.f));
    }
    s.alignEnd = params[ALIGN_END].getValue() > .5f;
    s.oneShot = params[ONE_SHOT].getValue() > .5f;
    s.hold =
        params[HOLD].getValue() > .5f || inputs[HOLD_GATE].getVoltage() >= 1.f;
    if (loadRegionSettleTime > 0.f && loop.speedHold.active && s.mode == 2)
      s.hold = true;
    unsigned manualMute = params[MUTE].getValue() > .5f ? 65535u : 0u;
    unsigned solo = 0, paused = 0;
    for (int i = 0; i < s.count; ++i) {
      s.directions[i] = int(params[LOOP_DIRECTION + i].getValue());
      if (params[LOOP_MUTE + i].getValue() > .5f) manualMute |= 1u << i;
      if (params[LOOP_SOLO + i].getValue() > .5f) solo |= 1u << i;
      if (params[LOOP_PAUSE + i].getValue() > .5f) paused |= 1u << i;
    }
    if (solo) manualMute |= ((1u << s.count) - 1u) & ~solo;
    unsigned eraseMask = writeClock.erase;
    if (clockTick && (loop.initial || rec || eraseMask)) {
      unsigned mark = clockMarkCount.load();
      if (mark < clockMarks.size()) {
        clockMarks[mark].store(float(
            loop.initial ? loop.captured
                         : loop.sourceStart(0) +
                               loop.playbackPosition(0, s.directions[0])));
        clockMarkCount.store(mark + 1, std::memory_order_release);
        if (loop.initial || recordedBeatFrames.load() <= 0.f) {
          float beat = phlooper::recordedBeatFromMarks(clockMarks, mark + 1);
          if (beat > 0.f) recordedBeatFrames.store(beat);
        }
      }
    }
    unsigned stopMask = gates(STOP_GATE) | paused |
                        (params[STOP].getValue() > .5f ? 65535u : 0u);
    // Patch cables can take several samples to propagate restored CV values.
    // Adopt the loaded region immediately without resetting saved playheads.
    if (loadRegionSettleTime > 0.f && loop.size) {
      loop.activeStart.fill(-1);
      loadRegionSettleTime =
          std::max(0.f, loadRegionSettleTime - args.sampleTime);
    }
    auto out = loop.process(input, args.sampleRate, s, rec, eraseMask, restart,
                            gates(MUTE_GATE) | manualMute, stopMask,
                            inputs[RIGHT].isConnected(), &channelInputs);
    if (loop.changedLengths)
      for (int i = 0; i < s.count; ++i)
        if (loop.changedLengths & (1u << i)) {
          const auto& length = loop.beatLengths[i];
          beatLengthVisual[i].store(
              packRange({length.enabled ? length.input : -1.f, length.value}),
              std::memory_order_relaxed);
        }
    speedHoldVisual.store(loop.speedHold.active, std::memory_order_relaxed);
    recordVisual.store(loop.initial ? 65535u : rec & ~eraseMask & ~stopMask,
                       std::memory_order_relaxed);
    eraseVisual.store(loop.initial ? 0u : eraseMask & ~stopMask,
                      std::memory_order_relaxed);
    out.l *= outputGain;
    out.r *= outputGain;
    bool polyOutput = params[OUTPUT_MODE].getValue() > .5f;
    outputs[OUT_L].setChannels(polyOutput ? s.count : 1);
    outputs[OUT_R].setChannels(polyOutput ? s.count : 1);
    phlooper::Frame outputMeterFrame;
    for (int i = 0; i < (polyOutput ? s.count : 1); ++i) {
      outputs[OUT_L].setVoltage(
          polyOutput ? loop.outputs[i].l * outputGain : out.l, i);
      outputs[OUT_R].setVoltage(
          polyOutput ? loop.outputs[i].r * outputGain : out.r, i);
    }
    if (polyOutput) {
      for (int i = 0; i < s.count; ++i) {
        outputMeterFrame.l = std::max(
            outputMeterFrame.l, std::fabs(loop.outputs[i].l * outputGain));
        outputMeterFrame.r = std::max(
            outputMeterFrame.r, std::fabs(loop.outputs[i].r * outputGain));
      }
    } else
      outputMeterFrame = out;
    outputMeter.process(outputMeterFrame.l, outputMeterFrame.r,
                        args.sampleTime);
    outputs[EOC].setChannels(s.count);
    for (int i = 0; i < s.count; ++i)
      outputs[PHASE].setVoltage(float(loop.phase(i, s.directions[i]) * 10.), i);
    for (int i = 0; i < 16; ++i) {
      if ((restart & (1u << i)) ||
          ((loop.completed & (1u << i)) && !loop.shotFinished[i]))
        startBlink[i].fetch_add(1, std::memory_order_relaxed);
      if (loop.completed & (1u << i)) endPulse[i].trigger(.001f);
      bool high = endPulse[i].process(args.sampleTime);
      if (i < s.count) outputs[EOC].setVoltage(high ? 10.f : 0.f, i);
    }
    if (++waveformDivider >= 64) {
      waveformDivider = 0;
      uint64_t requestedRange = waveformRange.load(std::memory_order_acquire);
      if (requestedRange != waveformSamplingRange) {
        waveformSamplingRange = requestedRange;
        waveformCursor = 0;
      }
      auto range = unpackRange(requestedRange);
      int size = loop.initial ? loop.captured : loop.size;
      for (int work = 0; work < 8; ++work) {
        waveformCursor %= s.count * phlooper::waveformBins;
        int voice = waveformCursor / phlooper::waveformBins;
        int bin = waveformCursor++ % phlooper::waveformBins;
        auto value = phlooper::sampleWaveformBin(loop.audio[voice].get(), size,
                                                 loop.stereo[voice], bin,
                                                 range.start, range.end);
        waveform[voice].low[bin].store(value.low, std::memory_order_relaxed);
        waveform[voice].high[bin].store(value.high, std::memory_order_relaxed);
        waveform[voice].range[bin].store(requestedRange,
                                         std::memory_order_release);
      }
    }
    frames.store(loop.initial ? loop.captured : loop.size,
                 std::memory_order_relaxed);
    initialRecording.store(loop.initial, std::memory_order_relaxed);
    recording.store(loop.initial || rec, std::memory_order_relaxed);
    lights[RECORD_LIGHT].setBrightness(loop.initial || rec ? 1.f : 0.f);
    // Publish display snapshots at 750 Hz, independently of audio/EOC timing.
    if (++visualDivider < 64) return;
    {
      std::unique_lock<std::mutex> lock(storage, std::try_to_lock);
      if (lock.owns_lock()) updateStorageSnapshot();
    }
    visualDivider = 0;
    for (int i = 0; i < 16; ++i) {
      auto& visual = writeVisual[i];
      auto& span = loop.writeSpans[i];
      float total = float(std::max(1, loop.size));
      visual.from.store(loop.initial ? 0.f : (span.base + span.from) / total,
                        std::memory_order_relaxed);
      visual.extent.store(loop.initial ? 1.f : span.extent / total,
                          std::memory_order_relaxed);
      visual.base.store(loop.initial ? 0.f : span.base / total,
                        std::memory_order_relaxed);
      visual.period.store(loop.initial ? 1.f : span.period / total,
                          std::memory_order_relaxed);
      visual.kind.store(loop.initial ? 1 : span.kind,
                        std::memory_order_relaxed);
      if (loop.initial) {
        positions[i].store(1.f, std::memory_order_relaxed);
        starts[i].store(0.f, std::memory_order_relaxed);
        ends[i].store(1.f, std::memory_order_relaxed);
        continue;
      }
      float start = float(loop.sourceStart(i));
      positions[i].store(
          loop.size
              ? float((start +
                       loop.playbackPosition(
                           i, int(params[LOOP_DIRECTION + i].getValue()))) /
                      loop.size)
              : 0.f,
          std::memory_order_relaxed);
      starts[i].store(loop.size ? start / loop.size : 0.f,
                      std::memory_order_relaxed);
      ends[i].store(
          loop.size ? float((start + loop.periods[i]) / loop.size) : 1.f,
          std::memory_order_relaxed);
    }
  }
  // Prepare added voices off the audio thread. They become available together
  // at a sample boundary; old playback remains valid while copying finishes.
  void expandLoops(int count) {
    if (count <= createdLoops.load() || createdLoops.load() <= 0) return;
    auto sourceState = readStorageSnapshot();
    int existing = sourceState.created, size = sourceState.size;
    if (sourceState.initial || !size || existing <= 0 || count <= existing)
      return;
    {
      std::lock_guard<std::mutex> guard(storage);
      if (pendingStorage) return;
    }
    auto change = std::unique_ptr<StorageTransfer>(new StorageTransfer);
    change->first = existing;
    change->count = clamp(count, 1, 16);
    change->size = size;
    change->version = sourceState.version;
    const int mode = int(params[EXPANSION].getValue());
    for (int voice = existing; voice < change->count; ++voice) {
      change->audio[voice].allocate(phlooper::capacity * 2);
      int source = phlooper::expansionSource(voice, existing, mode);
      for (int i = 0; i < size * 2; ++i)
        change->audio[voice][i] =
            source >= 0 ? float(sourceState.audio[source][i]) : 0.f;
      change->stereo[voice] = source >= 0 && sourceState.stereo[source];
    }
    queueStorageTransfer(std::move(change));
  }
  void load(const std::string& path) {
    try {
      auto wav = phlooper::loadWav(path);
      int available = int(wav.samples.size() / wav.channels);
      int n = int(std::min(double(phlooper::capacity),
                           double(available) * phlooper::rate / wav.rate));
      if (n < 1) throw std::runtime_error("Empty WAV");
      std::vector<float> converted(n * 2);
      for (int i = 0; i < n; ++i) {
        double p = double(i) * wav.rate / phlooper::rate;
        int a = std::min(available - 1, int(p)),
            b = std::min(available - 1, a + 1);
        float f = float(p - a);
        for (int ch = 0; ch < 2; ++ch) {
          int c = std::min(ch, wav.channels - 1);
          converted[2 * i + ch] =
              5.f * (wav.samples[a * wav.channels + c] * (1 - f) +
                     wav.samples[b * wav.channels + c] * f);
        }
      }
      auto change = std::unique_ptr<StorageTransfer>(new StorageTransfer);
      change->replace = true;
      change->count = clamp(int(params[COUNT].getValue()), 1, 16);
      change->size = n;
      for (int i = 0; i < 16; ++i) {
        change->audio[i].allocate(phlooper::capacity * 2);
        if (i >= change->count) continue;
        std::copy(converted.begin(), converted.end(), change->audio[i].get());
        change->stereo[i] = wav.channels > 1;
      }
      queueStorageTransfer(std::move(change));
      error.clear();
    } catch (const std::exception& e) {
      error = e.what();
    }
  }
  json_t* toJson() override {
    json_t* root = Module::toJson();
    auto* savedParams = json_object_get(root, "params");
    for (size_t i = json_array_size(savedParams); i > 0; --i) {
      auto* saved = json_array_get(savedParams, i - 1);
      if (json_integer_value(json_object_get(saved, "id")) == RECORD)
        json_array_remove(savedParams, i - 1);
    }
    return root;
  }
  void fromJson(json_t* root) override {
    Module::fromJson(root);
    params[RECORD].setValue(0.f);
    recording.store(false, std::memory_order_relaxed);
    writeClock = {};
    queuedRecord = 0;
    queuedErase = 0;
  }
  json_t* dataToJson() override {
    const auto loop = readStorageSnapshot();
    auto* root = json_object();
    json_object_set_new(root, "createdLoops", json_integer(createdLoops));
    json_object_set_new(root, "compactUi", json_boolean(compactUi));
    auto* marks = json_array();
    for (unsigned i = 0; i < clockMarkCount.load(); ++i)
      json_array_append_new(marks, json_real(clockMarks[i].load()));
    json_object_set_new(root, "clockMarks", marks);
    json_object_set_new(root, "beatFrames",
                        json_real(recordedBeatFrames.load()));
    auto* lengths = json_array();
    for (const auto& length : loop.beatLengths)
      json_array_append_new(
          lengths,
          json_pack("[ffib]", double(length.input), double(length.value),
                    length.frames, int(length.enabled)));
    json_object_set_new(root, "beatLengths", lengths);
    auto* heads = json_array();
    auto* starts = json_array();
    auto* returning = json_array();
    for (int i = 0; i < 16; ++i) {
      json_array_append_new(returning, json_boolean(loop.returning[i]));
      json_array_append_new(heads, json_real(loop.head[i]));
      json_array_append_new(starts, json_integer(loop.activeStart[i]));
    }
    json_object_set_new(root, "returning", returning);
    auto* shotFinished = json_array();
    auto* shotLegs = json_array();
    for (int i = 0; i < 16; ++i) {
      json_array_append_new(shotFinished, json_boolean(loop.shotFinished[i]));
      json_array_append_new(shotLegs, json_integer(loop.shotLegs[i]));
    }
    json_object_set_new(root, "shotFinished", shotFinished);
    json_object_set_new(root, "shotLegs", shotLegs);
    json_object_set_new(root, "wasOneShot", json_boolean(loop.wasOneShot));
    json_object_set_new(root, "heads", heads);
    json_object_set_new(root, "starts", starts);
    if (loop.speedHold.active) {
      auto& state = loop.speedHold;
      auto* held = json_object();
      json_object_set_new(held, "count", json_integer(state.count));
      json_object_set_new(held, "size", json_integer(state.size));
      json_object_set_new(held, "clock", json_real(state.clock));
      json_object_set_new(held, "duration", json_real(state.duration));
      json_object_set_new(held, "globalSpeed", json_real(state.globalSpeed));
      auto* channels = json_array();
      for (int i = 0; i < state.count; ++i) {
        auto* channel = json_array();
        for (double value :
             {state.starts[i], state.periods[i], state.speeds[i],
              state.phases[i], state.restartPhases[i],
              double(state.restartReturning[i]), state.controlScales[i]})
          json_array_append_new(channel, json_real(value));
        json_array_append_new(channels, channel);
      }
      json_object_set_new(held, "channels", channels);
      json_object_set_new(root, "speedHold", held);
    }
    return root;
  }
  void dataFromJson(json_t* root) override {
    auto* created = json_object_get(root, "createdLoops");
    createdLoops =
        created ? clamp(int(json_integer_value(created)), 0, 16) : 16;
    compactUi = json_is_true(json_object_get(root, "compactUi"));
    clockMarkCount.store(0);
    double beat = json_number_value(json_object_get(root, "beatFrames"));
    recordedBeatFrames.store(
        std::isfinite(beat) && beat > 0
            ? std::min(double(phlooper::capacity) * 16., beat)
            : 0.f);
    auto* marks = json_object_get(root, "clockMarks");
    unsigned count =
        std::min(size_t(clockMarks.size()), json_array_size(marks));
    for (unsigned i = 0; i < count; ++i) {
      double value = json_number_value(json_array_get(marks, i));
      clockMarks[i].store(
          std::isfinite(value)
              ? clamp(float(value), 0.f, float(phlooper::capacity))
              : 0.f);
    }
    clockMarkCount.store(count);
    float markedBeat = phlooper::recordedBeatFromMarks(clockMarks, count);
    if (markedBeat > 0.f) recordedBeatFrames.store(markedBeat);

    std::lock_guard<std::mutex> lock(storage);
    auto* lengths = json_object_get(root, "beatLengths");
    for (int i = 0; i < 16; ++i) {
      auto* saved = json_array_get(lengths, i);
      auto& length = loop.beatLengths[i];
      double raw = json_number_value(json_array_get(saved, 0));
      double value = json_number_value(json_array_get(saved, 1));
      int size = int(json_integer_value(json_array_get(saved, 2)));
      length = {};
      if (json_array_size(saved) == 4 && std::isfinite(raw) && raw >= .001 &&
          raw <= 1 && std::isfinite(value) && value >= .001 && value <= 1 &&
          size > 0 && size <= loop.limit) {
        length.input = float(raw);
        length.value = float(value);
        length.frames = size;
        length.enabled = json_is_true(json_array_get(saved, 3));
      }
      beatLengthVisual[i] =
          packRange({length.enabled ? length.input : -1.f, length.value});
    }
    loop.lengthMode = int(params[MODE].getValue());
    auto* heads = json_object_get(root, "heads");
    auto* starts = json_object_get(root, "starts");
    auto* returning = json_object_get(root, "returning");
    for (int i = 0; i < 16; ++i) {
      loop.returning[i] = json_is_true(json_array_get(returning, i));
      loop.wasOneShot = json_is_true(json_object_get(root, "wasOneShot"));
      for (int i = 0; i < 16; ++i) {
        loop.shotFinished[i] = json_is_true(
            json_array_get(json_object_get(root, "shotFinished"), i));
        loop.shotLegs[i] = clamp(int(json_integer_value(json_array_get(
                                     json_object_get(root, "shotLegs"), i))),
                                 0, 2);
        loop.previousDirection[i] = int(params[LOOP_DIRECTION + i].getValue());
      }
      loop.previousDirection[i] = int(params[LOOP_DIRECTION + i].getValue());
      auto* h = json_array_get(heads, i);
      double value = json_is_number(h) ? json_number_value(h) : 0.;
      loop.head[i] = std::isfinite(value)
                         ? std::max(0., std::min(double(loop.limit), value))
                         : 0.;
      auto* start = json_array_get(starts, i);
      loop.activeStart[i] =
          json_is_integer(start)
              ? int(std::max(json_int_t(-1),
                             std::min(json_int_t(loop.limit - 1),
                                      json_integer_value(start))))
              : -1;
    }
    loop.speedHold = {};
    auto* held = json_object_get(root, "speedHold");
    if (json_is_object(held)) {
      phlooper::Engine::SpeedHoldState state;
      state.count = int(json_integer_value(json_object_get(held, "count")));
      state.size = int(json_integer_value(json_object_get(held, "size")));
      state.clock = json_number_value(json_object_get(held, "clock"));
      state.duration = json_number_value(json_object_get(held, "duration"));
      state.globalSpeed =
          json_number_value(json_object_get(held, "globalSpeed"));
      bool valid = state.count >= 1 && state.count <= 16 && state.size > 0 &&
                   state.size <= loop.limit && std::isfinite(state.clock) &&
                   state.clock >= 0 && state.clock < 1 &&
                   std::isfinite(state.duration) && state.duration > 0 &&
                   state.duration <= loop.limit * 80. &&
                   std::isfinite(state.globalSpeed) &&
                   state.globalSpeed >= .25 && state.globalSpeed <= 4;
      auto* channels = json_object_get(held, "channels");
      valid &= json_array_size(channels) == size_t(std::max(0, state.count));
      for (int i = 0; valid && i < state.count; ++i) {
        auto* channel = json_array_get(channels, i);
        state.starts[i] = json_number_value(json_array_get(channel, 0));
        state.periods[i] = json_number_value(json_array_get(channel, 1));
        state.speeds[i] = json_number_value(json_array_get(channel, 2));
        state.phases[i] = json_number_value(json_array_get(channel, 3));
        state.restartPhases[i] =
            json_array_size(channel) >= 6
                ? json_number_value(json_array_get(channel, 4))
                : state.phases[i];
        state.restartReturning[i] =
            json_array_size(channel) >= 6
                ? json_number_value(json_array_get(channel, 5)) != 0
                : loop.returning[i];
        state.controlScales[i] =
            json_array_size(channel) >= 7
                ? json_number_value(json_array_get(channel, 6))
                : 1.;
        valid =
            (json_array_size(channel) == 4 || json_array_size(channel) == 6 ||
             json_array_size(channel) == 7) &&
            std::isfinite(state.controlScales[i]) &&
            state.controlScales[i] >= .0625 && state.controlScales[i] <= 16. &&
            std::isfinite(state.restartPhases[i]) &&
            state.restartPhases[i] >= 0 && state.restartPhases[i] < 1 &&
            std::isfinite(state.starts[i]) && state.starts[i] >= 0 &&
            state.starts[i] < state.size && std::isfinite(state.periods[i]) &&
            state.periods[i] > 0 && state.periods[i] <= loop.limit + 1e-6 &&
            std::isfinite(state.speeds[i]) && state.speeds[i] >= .0125 &&
            state.speeds[i] <= 32 && std::isfinite(state.phases[i]) &&
            state.phases[i] >= 0 && state.phases[i] < 1 &&
            std::fabs(state.periods[i] / state.speeds[i] - state.duration) <
                1e-6;
      }
      if (valid) {
        state.active = true;
        loop.speedHold = state;
      }
    }
    updateStorageSnapshot();
  }
  void exportWavs(const std::string& path, int voice) {
    try {
      const auto loop = readStorageSnapshot();
      int n = loop.initial ? loop.captured : loop.size;
      if (!n) throw std::runtime_error("No recorded audio to export");
      std::string base = path;
      if (base.size() >= 4 && base.substr(base.size() - 4) == ".wav")
        base.resize(base.size() - 4);
      std::vector<std::string> paths;
      int first = voice < 0 ? 0 : voice, last = voice < 0 ? 16 : voice + 1;
      bool overwrite = false;
      for (int i = first; i < last; ++i) {
        paths.push_back(voice < 0
                            ? base + "-loop-" + std::to_string(i + 1) + ".wav"
                            : base + ".wav");
        overwrite |= system::exists(paths.back());
      }
      if (overwrite && !osdialog_message(OSDIALOG_WARNING, OSDIALOG_YES_NO,
                                         "Replace existing export WAV files?"))
        return;
      std::vector<float> snapshot(n * 2);
      for (int i = first; i < last; ++i) {
        int source = loop.created > 0 && i >= loop.created ? 0 : i;
        bool stereo = loop.stereo[source];
        std::copy(loop.audio[source].get(), loop.audio[source].get() + n * 2,
                  snapshot.begin());
        phlooper::saveWav(paths[i - first], snapshot.data(), n, stereo);
      }
    } catch (const std::exception& e) {
      osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, e.what());
    }
  }
  void onSave(const SaveEvent&) override {
    const auto loop = readStorageSnapshot();
    int n = loop.initial ? loop.captured : loop.size;
    try {
      std::string dir = createPatchStorageDirectory();
      if (!n) {
        std::remove((dir + "/audio-index.txt").c_str());
        for (const auto& path : system::getEntries(dir))
          if (system::getFilename(path).find("audio-") == 0 &&
              system::getExtension(path) == ".wav")
            std::remove(path.c_str());
        for (int i = 0; i < 16; ++i)
          std::remove(
              (dir + "/loop-" + std::to_string(i + 1) + ".wav").c_str());
        return;
      }
      std::array<std::string, 16> files;
      std::vector<float> snapshot(n * 2);
      for (int i = 0; i < 16; ++i) {
        if (loop.created > 0 && i >= loop.created) {
          files[i] = files[0];
          continue;
        }
        bool stereo = loop.stereo[i];
        std::copy(loop.audio[i].get(), loop.audio[i].get() + n * 2,
                  snapshot.begin());
        files[i] = phlooper::storeAudio(dir, snapshot.data(), n, stereo);
      }
      phlooper::writeAudioIndex(dir, files);
      for (const auto& path : system::getEntries(dir)) {
        auto name = system::getFilename(path);
        if ((name.find("audio-") == 0 || name.find("loop-") == 0) &&
            system::getExtension(name) == ".wav" &&
            std::find(files.begin(), files.end(), name) == files.end())
          std::remove(path.c_str());
      }
    } catch (const std::exception& e) {
      WARN("Phlooper save: %s", e.what());
    }
  }
  void onAdd(const AddEvent&) override {
    storageAttached.store(APP && APP->engine &&
                          APP->engine->getModule_NoLock(id) == this);
    std::lock_guard<std::mutex> lock(storage);
    std::array<std::string, 16> files;
    try {
      files = phlooper::readAudioIndex(getPatchStorageDirectory());
    } catch (const std::exception& e) {
      WARN("Phlooper load: %s", e.what());
      loop.size = 0;
      frames = 0;
      return;
    }
    for (int i = 0; i < (createdLoops > 0 ? createdLoops.load() : 16); ++i) {
      try {
        auto previous = std::find(files.begin(), files.begin() + i, files[i]);
        if (previous != files.begin() + i) {
          int source = int(previous - files.begin());
          std::copy(loop.audio[source].get(),
                    loop.audio[source].get() + loop.size * 2,
                    loop.audio[i].get());
          loop.stereo[i] = loop.stereo[source];
          continue;
        }
        auto wav =
            phlooper::loadWav(getPatchStorageDirectory() + "/" + files[i]);
        int n = std::min(loop.limit, int(wav.samples.size() / wav.channels));
        for (int j = 0; j < n; ++j)
          for (int ch = 0; ch < 2; ++ch)
            loop.audio[i][2 * j + ch] =
                wav.samples[j * wav.channels + std::min(ch, wav.channels - 1)] *
                5.f;
        if (i == 0) loop.size = n;
        if (n != loop.size) {
          loop.size = 0;
          break;
        }
        loop.stereo[i] = wav.channels > 1;
      } catch (const std::exception&) {
        if (loop.size) loop.size = 0;
        break;
      }
    }
    for (int i = 0; i < 16; ++i)
      if (loop.activeStart[i] >= loop.size) loop.activeStart[i] = -1;
    loadRegionSettleTime = .002f;
    frames = loop.size;
    updateStorageSnapshot();
  }
  void onRemove(const RemoveEvent&) override { storageAttached.store(false); }
  void onReset(const ResetEvent& e) override {
    Module::onReset(e);
    initializeRequest = true;
  }
};

std::string PhlooperRecordMixQuantity::getDisplayValueString() {
  float incoming = getValue() * 100.f;
  auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
  float retained =
      m && m->params[ComputerscarePhlooper::OVERDUB].getValue() > .5f
          ? 100.f
          : 100.f - incoming;
  return string::f("%.0f%% loop / %.0f%% input", retained, incoming);
}

float PhlooperLengthQuantity::getDisplayValue() {
  auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
  return m && m->params[ComputerscarePhlooper::MODE].getValue() == 3.f
             ? m->snappedMainValue(ComputerscarePhlooper::LENGTH) *
                   m->frames.load() /
                   phlooper::effectiveBeatFrames(m->frames.load(),
                                                 m->recordedBeatFrames.load())
             : ParamQuantity::getDisplayValue();
}
void PhlooperLengthQuantity::setDisplayValue(float value) {
  auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
  if (m && m->params[ComputerscarePhlooper::MODE].getValue() == 3.f) {
    float beat = m->recordedBeatFrames.load();
    setValue(value * phlooper::effectiveBeatFrames(m->frames.load(), beat) /
             std::max(1, m->frames.load()));
  } else
    ParamQuantity::setDisplayValue(value);
}
void PhlooperLengthQuantity::setDisplayValueString(std::string text) {
  auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
  if (m && m->params[ComputerscarePhlooper::MODE].getValue() == 3.f) {
    std::istringstream input(text);
    std::string whole, fraction, extra;
    if ((input >> whole >> fraction) && !(input >> extra) &&
        whole.find_first_not_of("0123456789") == std::string::npos &&
        fraction.find('/') != std::string::npos)
      text = whole + " + " + fraction;
  }
  ParamQuantity::setDisplayValueString(text);
}
std::string PhlooperLengthQuantity::getDisplayValueString() {
  auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
  return m && m->params[ComputerscarePhlooper::MODE].getValue() == 3.f
             ? phlooper::beatLengthLabel(getDisplayValue())
             : ParamQuantity::getDisplayValueString();
}
std::string PhlooperLengthQuantity::getUnit() {
  auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
  return m && m->params[ComputerscarePhlooper::MODE].getValue() == 3.f
             ? " beats"
             : ParamQuantity::getUnit();
}
std::string PhlooperLengthQuantity::getDescription() {
  auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
  return string::f("%.3f seconds",
                   (m ? m->frames.load() : 0) / 48000.f *
                       (m ? m->snappedMainValue(ComputerscarePhlooper::LENGTH)
                          : getValue()));
}

std::string PhlooperOffsetQuantity::getDisplayValueString() {
  auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
  if (m && m->params[ComputerscarePhlooper::MODE].getValue() == 3.f)
    return phlooper::beatLabel(getValue());
  return string::f("%+.3f", getDisplayValue());
}
float PhlooperOffsetQuantity::getDisplayValue() {
  auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
  if (m && m->params[ComputerscarePhlooper::MODE].getValue() == 3.f)
    return phlooper::beatValue(getValue());
  bool time = !m || m->params[ComputerscarePhlooper::MODE].getValue() == 0.f;
  return getValue() *
         (time                                                       ? 5.f
          : m->params[ComputerscarePhlooper::MODE].getValue() == 2.f ? 1.25f
                                                                     : 1.f);
}
void PhlooperOffsetQuantity::setDisplayValue(float value) {
  auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
  if (m && m->params[ComputerscarePhlooper::MODE].getValue() == 3.f) {
    int nearest = 0;
    for (int i = -40; i <= 40; ++i)
      if (std::abs(phlooper::beatValue(float(i) * .5f) - value) <
          std::abs(phlooper::beatValue(float(nearest) * .5f) - value))
        nearest = i;
    setValue(float(nearest) * .5f);
    return;
  }
  bool time = !m || m->params[ComputerscarePhlooper::MODE].getValue() == 0.f;
  setValue(value / (time ? 5.f
                    : m->params[ComputerscarePhlooper::MODE].getValue() == 2.f
                        ? 1.25f
                        : 1.f));
}

std::string PhlooperOffsetQuantity::getUnit() {
  auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
  int mode = m ? int(m->params[ComputerscarePhlooper::MODE].getValue()) : 0;
  return mode == 0   ? " ms per loop"
         : mode == 3 ? " beats per loop"
         : mode == 2 ? "% speed per loop"
                     : "% per loop";
}

struct PhlooperButton : app::Switch {
  struct Face : phlooper::WarpedDropdown {
    std::string caption;
    bool pressed = false;
    std::string label() override { return caption; }
    bool isPressed() override { return pressed; }
  } face;
  PhlooperButton() {
    momentary = true;
    box.size = Vec(42, 20);
    face.configure(42, 20, 4.f, 3.f, 1.2f, 1);
    face.faceColor = nvgRGB(36, 201, 166);
  }
  void initParamQuantity() override {
    app::Switch::initParamQuantity();
    // The widget starts momentary, then the panel configures latching buttons.
    // Initialize must reset both kinds; retain their randomization exclusions.
    if (auto* quantity = getParamQuantity()) quantity->resetEnabled = true;
  }
  void draw(const DrawArgs& args) override {
    auto* quantity = getParamQuantity();
    face.pressed = quantity && quantity->getValue() > .5f;
    auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
    if (m && paramId == ComputerscarePhlooper::HOLD)
      face.pressed |=
          m->inputs[ComputerscarePhlooper::HOLD_GATE].getVoltage() >= 1.f;
    face.faceColor = nvgRGB(36, 201, 166);
    if (m && paramId == ComputerscarePhlooper::ERASE && m->queuedErase.load()) {
      float pulse = .5f + .5f * std::sin(float(glfwGetTime()) * 5.f);
      face.faceColor = nvgRGB(235, int(170 + pulse * 60), 75);
    }
    face.draw(args);
  }
};

struct PhlooperRecordIndicator : widget::TransparentWidget {
  ComputerscarePhlooper* module = nullptr;
  PhlooperButton::Face face;
  PhlooperRecordIndicator() {
    box.size = Vec(15, 20);
    face.configure(15, 20, 2.f, 2.f, .8f, 31);
  }
  float pulse() const {
    return .5f +
           .5f * std::sin(float(std::fmod(glfwGetTime(), 1.25)) * 5.026548f);
  }
  void draw(const DrawArgs& args) override {
    bool on = module && (module->recording.load(std::memory_order_relaxed) ||
                         module->eraseVisual.load(std::memory_order_relaxed));
    face.pressed = false;
    float brightness = pulse();
    face.faceColor =
        on ? nvgRGB(238 + int(17 * brightness), 62 + int(14 * brightness),
                    67 + int(13 * brightness))
           : nvgRGBA(235, 205, 212, 210);
    if (module && (module->queuedRecord.load() || module->queuedErase.load()))
      face.faceColor = on ? nvgRGB(255, int(100 + 100 * brightness), 50)
                          : nvgRGBA(245, 207, 65, int(70 + 185 * brightness));
    face.draw(args);
  }
  void drawLayer(const DrawArgs& args, int layer) override {
    if (layer == 1 && !args.fb && module &&
        module->recording.load(std::memory_order_relaxed) &&
        settings::haloBrightness > 0.f) {
      nvgSave(args.vg);
      nvgGlobalCompositeOperation(args.vg, NVG_LIGHTER);
      nvgBeginPath(args.vg);
      nvgRect(args.vg, -12.f, -12.f, box.size.x + 24.f, box.size.y + 24.f);
      auto glow = nvgBoxGradient(
          args.vg, 1.f, 1.f, box.size.x - 2.f, box.size.y - 2.f, 3.f, 18.f,
          nvgRGBAf(1.f, .12f, .15f,
                   (.49f + .06f * pulse()) * settings::haloBrightness),
          nvgRGBA(255, 30, 38, 0));
      nvgFillPaint(args.vg, glow);
      nvgFill(args.vg);
      nvgRestore(args.vg);
    }
    widget::TransparentWidget::drawLayer(args, layer);
  }
};

static std::string phlooperChoiceDescription(int param, int value) {
  if (param == ComputerscarePhlooper::EXPANSION) {
    static const char* descriptions[] = {
        "Repeat a single recording; otherwise add silent loops.",
        "Repeat the existing recordings in order.", "Add silent loops.",
        "Repeat the final existing recording."};
    return descriptions[clamp(value, 0, 3)];
  }
  if (param == ComputerscarePhlooper::MODE) {
    static const char* descriptions[] = {
        "Offset changes loop duration in milliseconds.",
        "Offset changes loop duration by a percentage of Length.",
        "Offset changes playback speed by a percentage.",
        "Offset changes loop duration in recorded clock-beat fractions."};
    return descriptions[clamp(value, 0, 3)];
  }
  if (param == ComputerscarePhlooper::OVERDUB)
    return value == 0
               ? "Record mix crossfades existing audio toward incoming audio.\n"
                 "0% keeps the loop; 100% replaces it."
               : "Keep existing audio and add incoming audio at Record mix "
                 "level.\n"
                 "0% adds nothing; 100% adds the full input.";
  return "";
}

struct PhlooperDescribedChoiceItem : MenuItem {
  std::string description;
  std::function<bool()> checked;
  std::function<void()> action;
  void onAction(const event::Action& e) override { action(); }
  void step() override {
    rightText = CHECKMARK(checked());
    float width = bndLabelWidth(APP->window->vg, -1, text.c_str());
    std::istringstream lines(description);
    std::string line;
    int count = 0;
    while (std::getline(lines, line)) {
      width = std::max(width, bndLabelWidth(APP->window->vg, -1, line.c_str()));
      ++count;
    }
    box.size.x = width + 34.f;
    box.size.y = count ? 24.f + count * 18.f : 20.f;
    Widget::step();
  }
  void draw(const DrawArgs& args) override {
    if (description.empty()) {
      MenuItem::draw(args);
      return;
    }
    BNDwidgetState state =
        APP->event->hoveredWidget == this ? BND_HOVER : BND_DEFAULT;
    const BNDtheme* theme = bndGetTheme();
    if (state != BND_DEFAULT) {
      bndInnerBox(args.vg, 0.f, 0.f, box.size.x, box.size.y, 0, 0, 0, 0,
                  bndOffsetColor(theme->menuItemTheme.innerSelectedColor,
                                 theme->menuItemTheme.shadeTop),
                  bndOffsetColor(theme->menuItemTheme.innerSelectedColor,
                                 theme->menuItemTheme.shadeDown));
      state = BND_ACTIVE;
    }
    NVGcolor color = bndTextColor(&theme->menuItemTheme, state);
    NVGcolor detailColor = state == BND_DEFAULT
                               ? theme->menuTheme.textColor
                               : theme->menuTheme.textSelectedColor;
    bndIconLabelValue(args.vg, 0.f, 3.f, box.size.x, 18.f, -1, color, BND_LEFT,
                      BND_LABEL_FONT_SIZE, text.c_str(), nullptr);
    std::istringstream lines(description);
    std::string line;
    float y = 21.f;
    while (std::getline(lines, line)) {
      bndIconLabelValue(args.vg, 0.f, y, box.size.x, 18.f, -1, detailColor,
                        BND_LEFT, BND_LABEL_FONT_SIZE, line.c_str(), nullptr);
      y += 18.f;
    }
    float x = box.size.x - bndLabelWidth(args.vg, -1, rightText.c_str());
    bndIconLabelValue(args.vg, x, 0.f, box.size.x, 18.f, -1, color, BND_LEFT,
                      BND_LABEL_FONT_SIZE, rightText.c_str(), nullptr);
  }
};

struct PhlooperChoice : phlooper::WarpedDropdown {
  void draw(const DrawArgs& args) override {
    phlooper::WarpedDropdown::draw(args);
    bool pressed = isPressed();
    if (param == ComputerscarePhlooper::EXPANSION) {
      int mode = module ? int(module->params[param].getValue()) : 1;
      nvgSave(args.vg);
      nvgTranslate(args.vg, 1.f + (pressed ? upDepth + downDepth : 0.f),
                   2.f + (pressed ? (upDepth + downDepth) * .65f : 0.f));
      nvgScale(args.vg, pressed ? .55f : .7f, pressed ? .55f : .7f);
      nvgStrokeColor(args.vg, nvgRGB(15, 42, 36));
      nvgStrokeWidth(args.vg, 1.25f);
      nvgLineJoin(args.vg, NVG_ROUND);
      nvgLineCap(args.vg, NVG_ROUND);
      auto line = [&](std::initializer_list<Vec> points) {
        nvgBeginPath(args.vg);
        bool first = true;
        for (auto point : points) {
          if (first)
            nvgMoveTo(args.vg, point.x, point.y);
          else
            nvgLineTo(args.vg, point.x, point.y);
          first = false;
        }
        nvgStroke(args.vg);
      };
      if (mode == 1) {
        line({{5, 7}, {7, 4.7f}, {17, 5.2f}, {18, 9}});
        line({{15.5f, 7}, {18, 9}, {19.5f, 6}});
        line({{18, 12}, {16, 14.3f}, {6, 13.8f}, {5, 10}});
        line({{3.5f, 13}, {5, 10}, {7.5f, 12}});
      } else if (mode == 2) {
        line({{7, 5}, {15.5f, 4.6f}, {16, 13.5f}, {7.4f, 14}, {7, 5}});
      } else if (mode == 3) {
        line({{4, 9.5f}, {16, 9}, {12.5f, 6}});
        line({{16, 9}, {12, 12.5f}});
        line({{19, 4.5f}, {18.7f, 14.5f}});
      } else {
        line({{4, 9}, {9, 9.4f}, {13, 5}, {18, 5.3f}});
        line({{9, 9.4f}, {13, 14}, {18, 13.7f}});
      }
      nvgRestore(args.vg);
      return;
    }
  }
  std::shared_ptr<const phlooper::BrowserPreview> preview;
  ComputerscarePhlooper* module = nullptr;
  int param = 0;
  WeakPtr<ui::MenuOverlay> activeMenuOverlay;
  ui::Tooltip* hoverTooltip = nullptr;
  ~PhlooperChoice() { destroyHoverTooltip(); }
  void destroyHoverTooltip() {
    if (!hoverTooltip) return;
    APP->scene->removeChild(hoverTooltip);
    delete hoverTooltip;
    hoverTooltip = nullptr;
  }
  void onEnter(const event::Enter& e) override {
    if (module && settings::tooltips && !isPressed() && !hoverTooltip) {
      hoverTooltip = new ui::Tooltip;
      APP->scene->addChild(hoverTooltip);
    }
    phlooper::WarpedDropdown::onEnter(e);
  }
  void onLeave(const event::Leave& e) override {
    destroyHoverTooltip();
    phlooper::WarpedDropdown::onLeave(e);
  }
  void step() override {
    phlooper::WarpedDropdown::step();
    if (!module || !settings::tooltips || isPressed()) destroyHoverTooltip();
    if (hoverTooltip) {
      auto* quantity = module->getParamQuantity(param);
      hoverTooltip->text = (param == ComputerscarePhlooper::LOOP_DIRECTION
                                ? "All loop directions"
                                : quantity->getLabel()) +
                           std::string(": ") + label();
    }
  }
  std::string label() override {
    int value =
        module    ? int(module->params[param].getValue())
        : preview ? (param == ComputerscarePhlooper::MODE ? preview->mode
                                                          : preview->direction)
                  : 0;
    if (param == ComputerscarePhlooper::EXPANSION) {
      if (!module) value = 1;
      const char* names[] = {"Normal", "Cycle", "Zero", "Stall"};
      return names[clamp(value, 0, 3)];
    }
    if (param == ComputerscarePhlooper::COUNT)
      return std::to_string(module    ? value
                            : preview ? preview->count
                                      : 2) +
             " loops";
    if (param == ComputerscarePhlooper::MODE)
      return std::string(
          value == 0   ? "Length (ms)"
          : value == 1 ? "Length %"
          : value == 2
              ? (module && module->params
                                   [ComputerscarePhlooper::SPEED_OFFSET_CURVE]
                                       .getValue() > .5f
                     ? "Speed % mult"
                     : "Speed % lin")
              : "Beats");
    if (param == ComputerscarePhlooper::LOOP_DIRECTION) {
      if (module)
        for (int i = 1; i < 16; ++i)
          if (int(module->params[param + i].getValue()) != value)
            return "Mixed";
      return value == 0   ? "Forward"
             : value == 1 ? "Reverse"
             : value == 2 ? "Fwd / Rev"
                          : "Rev / Fwd";
    }
    return std::string(value ? "Add" : "Blend");
  }
  bool isPressed() override {
    auto* overlay = activeMenuOverlay.get();
    return overlay && !overlay->requestedDelete;
  }
  void onButton(const event::Button& e) override {
    if (module && e.action == GLFW_PRESS &&
        e.button == GLFW_MOUSE_BUTTON_LEFT) {
      destroyHoverTooltip();
      auto* menu = createMenu();
      activeMenuOverlay = menu->getAncestorOfType<ui::MenuOverlay>();
      int count = param == ComputerscarePhlooper::COUNT            ? 16
                  : param == ComputerscarePhlooper::LOOP_DIRECTION ? 4
                  : param == ComputerscarePhlooper::EXPANSION      ? 4
                  : param == ComputerscarePhlooper::MODE           ? 5
                                                                   : 3;
      for (int i = 0; i < count; ++i) {
        int value = param == ComputerscarePhlooper::COUNT  ? i + 1
                    : param == ComputerscarePhlooper::MODE ? (i == 3   ? 2
                                                              : i == 4 ? 3
                                                                       : i)
                                                           : i;
        bool speedChoice =
            param == ComputerscarePhlooper::MODE && (i == 2 || i == 3);
        int curve = i == 3 ? 1 : 0;
        const char* expansionNames[] = {"Normal", "Cycle", "Zero", "Stall"};
        std::string name = param == ComputerscarePhlooper::EXPANSION
                               ? expansionNames[i]
                           : param == ComputerscarePhlooper::COUNT
                               ? std::to_string(value) + " loops"
                           : param == ComputerscarePhlooper::MODE
                               ? (i == 0   ? "Length (ms)"
                                  : i == 1 ? "Length (%)"
                                  : i == 2 ? "Speed % Linear"
                                  : i == 3 ? "Speed % Mult"
                                           : "Beats")
                               : (i == 0   ? "Forward"
                                  : i == 1 ? "Reverse"
                                  : i == 2 ? "Forward then reverse"
                                           : "Reverse then forward");
        auto* item = new PhlooperDescribedChoiceItem;
        item->text = name;
        item->description = phlooperChoiceDescription(param, value);
        if (speedChoice)
          item->description +=
              curve ? "\nEach loop multiplies the previous loop's speed."
                    : "\nEach loop adds the same speed offset.";
        item->checked = [=]() {
          int channels =
              param == ComputerscarePhlooper::LOOP_DIRECTION ? 16 : 1;
          for (int j = 0; j < channels; ++j)
            if (module->params[param + j].getValue() != value) return false;
          if (speedChoice &&
              int(module->params[ComputerscarePhlooper::SPEED_OFFSET_CURVE]
                      .getValue()) != curve)
            return false;
          return true;
        };
        item->action = [=]() {
          if (param == ComputerscarePhlooper::COUNT) module->expandLoops(value);
          auto* changes = new history::ComplexAction;
          changes->name = "Phlooper mode";
          int channels =
              param == ComputerscarePhlooper::LOOP_DIRECTION ? 16 : 1;
          for (int j = 0; j < channels; ++j) {
            auto* change = new history::ParamChange;
            change->moduleId = module->id;
            change->paramId = param + j;
            change->oldValue = module->params[param + j].getValue();
            change->newValue = float(value);
            module->params[param + j].setValue(float(value));
            changes->push(change);
          }
          if (speedChoice) {
            auto* change = new history::ParamChange;
            change->moduleId = module->id;
            change->paramId = ComputerscarePhlooper::SPEED_OFFSET_CURVE;
            change->oldValue = module->params[change->paramId].getValue();
            change->newValue = float(curve);
            module->params[change->paramId].setValue(float(curve));
            changes->push(change);
          }
          APP->history->push(changes);
        };
        menu->addChild(item);
      }
      e.consume(this);
    }
  }
};
struct PhlooperTransportButton : ParamWidget {
  const char* letter = "M";
  bool directionButton = false;
  bool externallyActive = false;
  void draw(const DrawArgs& args) override {
    auto* quantity = getParamQuantity();
    bool active = externallyActive || (quantity && quantity->getValue() > .5f);
    nvgBeginPath(args.vg);
    nvgRect(args.vg, .3f, .3f, box.size.x - .6f, box.size.y - .6f);
    nvgFillColor(args.vg, active ? nvgRGB(192, 218, 172) : nvgRGB(35, 59, 54));
    nvgFill(args.vg);
    auto font =
        APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
    if (!font) return;
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, std::min(8.f, box.size.y - .5f));
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(args.vg, active ? nvgRGB(13, 29, 28) : nvgRGB(210, 219, 205));
    const char* caption = letter;
    if (directionButton) {
      int mode = quantity ? int(quantity->getValue()) : 0;
      caption = mode == 0 ? "F" : mode == 1 ? "R" : mode == 2 ? "B" : "RF";
    }
    nvgText(args.vg, box.size.x * .5f, box.size.y * .5f, caption, nullptr);
  }
  void onButton(const event::Button& e) override {
    ParamWidget::onButton(e);
    auto* quantity = getParamQuantity();
    if (quantity && e.action == GLFW_PRESS &&
        e.button == GLFW_MOUSE_BUTTON_LEFT) {
      auto* change = new history::ParamChange;
      change->name = quantity->getLabel();
      change->moduleId = module->id;
      change->paramId = paramId;
      change->oldValue = quantity->getValue();
      change->newValue = directionButton
                             ? float((int(change->oldValue) + 1) % 4)
                             : (change->oldValue > .5f ? 0.f : 1.f);
      quantity->setValue(change->newValue);
      APP->history->push(change);
      e.consume(this);
    }
  }
};
struct PhlooperView : widget::Widget {
  std::shared_ptr<const phlooper::BrowserPreview> preview;
  ComputerscarePhlooper* module = nullptr;
  PhlooperTransportButton* transport[16][4]{};
  std::array<unsigned, 16> lastStartBlink{};
  std::array<double, 16> startBlinkTime{};
  float startFlash(int voice) const {
    if (!module || !lastStartBlink[voice]) return 0.f;
    return clamp(1.f - float(glfwGetTime() - startBlinkTime[voice]) / .18f, 0.f,
                 1.f);
  }
  phlooper::TimeRange zoomRange;
  uint64_t waveformRange = 0;
  int dragVoice = -1;
  bool dragStartPoint = false;
  Vec dragMouse, dragRegion;
  float dragOld[3]{};
  bool canEdit() const {
    return module && module->frames.load() > 0 &&
           !module->initialRecording.load() &&
           !module->regionPolyControlled() &&
           module->params[ComputerscarePhlooper::HOLD].getValue() < .5f &&
           module->inputs[ComputerscarePhlooper::HOLD_GATE].getVoltage() <
               1.f &&
           !module->speedHoldVisual.load();
  }
  GLFWcursor* pointCursor = nullptr;
  bool cursorActive = false;
  ~PhlooperView() override {
    if (pointCursor) glfwDestroyCursor(pointCursor);
  }
  void setPointCursor(bool active) {
    if (active == cursorActive) return;
    if (active && !pointCursor)
      pointCursor = glfwCreateStandardCursor(GLFW_HRESIZE_CURSOR);
    glfwSetCursor(APP->window->win, active ? pointCursor : nullptr);
    cursorActive = active;
  }
  int hitPoint(Vec pos, bool& startPoint) const {
    if (!canEdit() || pos.x < visualLeft()) return -1;
    int count = clamp(
        int(module->params[ComputerscarePhlooper::COUNT].getValue()), 1, 16);
    float row = (box.size.y - 12.f) / count;
    int voice = int(std::floor((pos.y - 6.f) / row));
    if (voice < 0 || voice >= count) return -1;
    Vec region = requestedRegion(voice);
    float startDistance = std::fabs(pos.x - markerX(region.x, region.x));
    float endDistance = std::fabs(pos.x - markerX(region.x, region.y));
    if (std::min(startDistance, endDistance) > 7.f) return -1;
    startPoint = startDistance < endDistance;
    return voice;
  }
  void onHover(const event::Hover& e) override {
    widget::Widget::onHover(e);
    bool startPoint = false;
    bool hit = dragVoice >= 0 || hitPoint(e.pos, startPoint) >= 0;
    setPointCursor(hit);
    if (hit) e.consume(this);
  }
  void onEnter(const event::Enter& e) override {
    widget::Widget::onEnter(e);
    if (cursorActive) glfwSetCursor(APP->window->win, pointCursor);
  }
  void onLeave(const event::Leave& e) override {
    widget::Widget::onLeave(e);
    if (dragVoice < 0) setPointCursor(false);
  }
  void rememberDrag(int voice, bool startPoint) {
    dragVoice = voice;
    dragStartPoint = startPoint;
    dragRegion = requestedRegion(voice);
    int bases[] = {ComputerscarePhlooper::CUSTOM_START,
                   ComputerscarePhlooper::CUSTOM_LENGTH,
                   ComputerscarePhlooper::CUSTOM_ACTIVE};
    for (int j = 0; j < 3; ++j)
      dragOld[j] = module->params[bases[j] + voice].getValue();
  }
  void applyRegion(Vec edited) {
    float oldLength = dragRegion.y - dragRegion.x;
    module->params[ComputerscarePhlooper::CUSTOM_ACTIVE + dragVoice].setValue(
        1.f);
    module->params[ComputerscarePhlooper::CUSTOM_LENGTH + dragVoice].setValue(
        clamp(dragOld[1] + edited.y - edited.x - oldLength, -60000.f, 60000.f));
    Vec current = requestedRegion(dragVoice);
    auto& startParam =
        module->params[ComputerscarePhlooper::CUSTOM_START + dragVoice];
    startParam.setValue(
        clamp(startParam.getValue() + edited.x - current.x, -60000.f, 60000.f));
    Vec defaults = requestedRegion(dragVoice, false, dragVoice);
    if (std::fabs(edited.x - defaults.x) < 1e-6f &&
        std::fabs(edited.y - defaults.y) < 1e-6f)
      for (int base : {ComputerscarePhlooper::CUSTOM_START,
                       ComputerscarePhlooper::CUSTOM_LENGTH,
                       ComputerscarePhlooper::CUSTOM_ACTIVE})
        module->params[base + dragVoice].setValue(0.f);
  }
  void onButton(const event::Button& e) override {
    widget::Widget::onButton(e);
    if (e.isConsumed() || e.action != GLFW_PRESS ||
        (e.button != GLFW_MOUSE_BUTTON_LEFT &&
         e.button != GLFW_MOUSE_BUTTON_RIGHT))
      return;
    bool startPoint = false;
    int voice = hitPoint(e.pos, startPoint);
    if (voice < 0) return;
    rememberDrag(voice, startPoint);
    if (e.button == GLFW_MOUSE_BUTTON_RIGHT) {
      Vec defaults = requestedRegion(voice, false, voice);
      float delta =
          startPoint ? defaults.x - dragRegion.x : defaults.y - dragRegion.y;
      int frames = module->frames.load();
      auto edited = phlooper::dragLoopPoint({dragRegion.x, dragRegion.y},
                                            startPoint, delta, 48.f / frames,
                                            float(phlooper::capacity) / frames);
      applyRegion({edited.start, edited.end});
      onDragEnd(event::DragEnd{});
    }
    e.consume(this);
  }
  void onDragStart(const event::DragStart& e) override {
    if (dragVoice < 0 || !module) return;
    dragMouse = APP->scene->rack->getMousePos();
    setPointCursor(true);
  }
  void onDragMove(const event::DragMove& e) override {
    if (dragVoice < 0 || !canEdit()) return;
    float delta = (APP->scene->rack->getMousePos().x - dragMouse.x) *
                  (zoomRange.end - zoomRange.start) /
                  (box.size.x - visualLeft());
    int frames = module->frames.load();
    if (frames <= 0) return;
    float grid = 0.f;
    if (module->params[ComputerscarePhlooper::MODE].getValue() == 3.f) {
      float beat = module->recordedBeatFrames.load();
      grid = std::abs(phlooper::beatValue(
                 module->params[ComputerscarePhlooper::OFFSET].getValue())) *
             phlooper::effectiveBeatFrames(frames, beat) / frames;
    }
    // Keep the free Start knob as the grid anchor, including its mono CV.
    Vec defaults = requestedRegion(dragVoice, false, dragVoice);
    auto edited = phlooper::dragLoopPointOnGrid(
        {dragRegion.x, dragRegion.y}, dragStartPoint, delta, 48.f / frames,
        float(phlooper::capacity) / frames, grid, defaults.x);
    applyRegion({edited.start, edited.end});
  }
  void onDragEnd(const event::DragEnd& e) override {
    if (dragVoice < 0 || !module) return;
    auto* changes = new history::ComplexAction;
    changes->name = "Edit Phlooper loop points";
    int bases[] = {ComputerscarePhlooper::CUSTOM_START,
                   ComputerscarePhlooper::CUSTOM_LENGTH,
                   ComputerscarePhlooper::CUSTOM_ACTIVE};
    bool changed = false;
    for (int j = 0; j < 3; ++j) {
      int id = bases[j] + dragVoice;
      float value = module->params[id].getValue();
      if (value == dragOld[j]) continue;
      auto* change = new history::ParamChange;
      change->moduleId = module->id;
      change->paramId = id;
      change->oldValue = dragOld[j];
      change->newValue = value;
      changes->push(change);
      changed = true;
    }
    if (changed)
      APP->history->push(changes);
    else
      delete changes;
    dragVoice = -1;
    setPointCursor(false);
  }
  bool showTransport() const {
    return module &&
           module->params[ComputerscarePhlooper::SHOW_TRANSPORT].getValue() >
               .5f;
  }
  float visualLeft() const { return showTransport() ? 52.f : 0.f; }
  float visualX(float position) const {
    return visualLeft() + (box.size.x - visualLeft()) *
                              (position - zoomRange.start) /
                              (zoomRange.end - zoomRange.start);
  }

  static float wrapWav(float position) {
    return position - std::floor(position);
  }
  float markerX(float start, float end) const {
    return visualX(phlooper::loopRegionPoint(start, end, zoomRange));
  }
  Vec requestedRegion(int voice, bool original = false,
                      int defaultVoice = -1) const {
    if (!module) {
      float start = preview ? preview->regionStart(voice) : .2f;
      return Vec(start, start + (preview ? preview->length : .8f));
    }
    if (!original && module->speedHoldVisual.load(std::memory_order_relaxed) &&
        int(module->params[ComputerscarePhlooper::MODE].getValue()) == 2)
      return Vec(module->starts[voice].load(), module->ends[voice].load());
    auto cv = [&](int port, int channel) {
      auto& input = module->inputs[port];
      return input.getChannels() == 1        ? input.getVoltage()
             : channel < input.getChannels() ? input.getVoltage(channel)
                                             : 0.f;
    };
    bool hold =
        !original &&
        (module->params[ComputerscarePhlooper::HOLD].getValue() > .5f ||
         module->inputs[ComputerscarePhlooper::HOLD_GATE].getVoltage() >= 1.f);
    float start =
        clamp(module->params[ComputerscarePhlooper::START].getValue() +
                  cv(ComputerscarePhlooper::START_CV, voice) / 10.f,
              0.f, 1.f);
    float length =
        clamp(module->params[ComputerscarePhlooper::LENGTH].getValue() +
                  cv(ComputerscarePhlooper::LENGTH_CV, hold ? 0 : voice) / 10.f,
              .001f, 1.f);
    int frames = module->frames.load(std::memory_order_relaxed);
    if (frames <= 0) return Vec(start, start + length);
    int mode = int(module->params[ComputerscarePhlooper::MODE].getValue());
    length = module->resolvedLength(hold ? 0 : voice, length);
    int offsetVoice = hold ? 0 : voice;
    float offset = module->offsetFor(offsetVoice, mode, hold);
    double period = std::max(1, int(length * frames + (mode == 3 ? .5f : 0.f)));
    if (mode == 0)
      period += offset * phlooper::rate / 1000.;
    else if (mode == 1)
      period *= 1. + offset / 100.;
    else if (mode == 3) {
      float beat = module->recordedBeatFrames.load();
      period += offset * phlooper::effectiveBeatFrames(frames, beat);
    }
    if (module->customRegion(hold ? 0 : voice) &&
        (hold ? 0 : voice) != defaultVoice)
      period += module
                    ->params[ComputerscarePhlooper::CUSTOM_LENGTH +
                             (hold ? 0 : voice)]
                    .getValue() *
                frames;
    period = std::max(48., std::min(double(phlooper::capacity), period));
    start = float(std::min(frames - 1,
                           int(start * frames + (mode == 3 ? .5f : 0.f)))) /
            frames;
    if (voice > 0 &&
        module->params[ComputerscarePhlooper::ALIGN_END].getValue() > .5f) {
      Vec reference = requestedRegion(0, original, defaultVoice);
      start += (reference.y - reference.x) - float(period / frames);
    }
    if (voice != defaultVoice && module->customRegion(voice))
      start += module->params[ComputerscarePhlooper::CUSTOM_START + voice]
                   .getValue();
    return Vec(start, start + float(period / frames));
  }
  NVGcolor pointColor(int voice, bool start) const {
    NVGcolor color = nvgRGB(240, 243, 240);
    if (module && module->customRegion(voice)) {
      Vec current = requestedRegion(voice);
      Vec defaults = requestedRegion(voice, false, voice);
      if (std::fabs((start ? current.x : current.y) -
                    (start ? defaults.x : defaults.y)) > 1e-6f)
        color = nvgRGB(235, 208, 70);
    }
    return start ? nvgLerpRGBA(color, COLOR_COMPUTERSCARE_GREEN,
                               startFlash(voice))
                 : color;
  }
  void drawLoopMarker(const DrawArgs& args, float x, float y, float height,
                      bool start, NVGcolor color = nvgRGB(240, 243, 240)) {
    float tip = x + (start ? 1.f : -1.f) * std::min(3.f, height);
    nvgBeginPath(args.vg);
    nvgMoveTo(args.vg, tip, y - height);
    nvgLineTo(args.vg, x, y - height);
    nvgLineTo(args.vg, x, y + height);
    nvgLineTo(args.vg, tip, y + height);
    nvgStrokeColor(args.vg, nvgRGB(13, 29, 28));
    nvgStrokeWidth(args.vg, 3.f);
    nvgStroke(args.vg);
    nvgStrokeColor(args.vg, color);
    nvgStrokeWidth(args.vg, 1.2f);
    nvgStroke(args.vg);
  }
  void drawOriginalMarkers(const DrawArgs& args, int voice, float y,
                           float height) {
    if (!module ||
        !(module->speedHoldVisual.load(std::memory_order_relaxed) ||
          module->params[ComputerscarePhlooper::HOLD].getValue() > .5f ||
          module->inputs[ComputerscarePhlooper::HOLD_GATE].getVoltage() >= 1.f))
      return;
    Vec original = requestedRegion(voice, true);
    NVGcolor yellow = nvgRGB(235, 208, 70);
    drawLoopMarker(args, markerX(original.x, original.x), y, height * .78f,
                   true, yellow);
    drawLoopMarker(args, markerX(original.x, original.y), y, height * .78f,
                   false, yellow);
  }
  void drawSpan(const DrawArgs& args, float from, float to, float y,
                float width, NVGcolor color) {
    auto xAt = [&](float value) { return visualX(value); };
    auto line = [&](float left, float right) {
      nvgBeginPath(args.vg);
      nvgMoveTo(args.vg, xAt(left), y);
      nvgLineTo(args.vg, xAt(right), y);
      nvgStrokeColor(args.vg, color);
      nvgStrokeWidth(args.vg, width);
      nvgStroke(args.vg);
    };
    float length = std::max(0.f, to - from);
    if (length >= 1.f) {
      line(zoomRange.start, zoomRange.end);
      return;
    }
    float start = wrapWav(from);
    int first = int(std::floor(zoomRange.start - start));
    int last = int(std::ceil(zoomRange.end - start));
    for (int copy = first; copy <= last; ++copy) {
      float left = std::max(zoomRange.start, start + copy);
      float right = std::min(zoomRange.end, start + copy + length);
      if (right > left) line(left, right);
    }
  }

  static void drawTracker(const DrawArgs& args, int i, float x, float y,
                          float dotScaleX, float dotScaleY) {
    // Stable, independent corner offsets give every loop its own silhouette.
    auto warp = [i](unsigned corner) {
      unsigned bits = unsigned(i + 1) * 0x9e3779b9u + corner * 0x85ebca6bu;
      bits ^= bits >> 16;
      bits *= 0x7feb352du;
      bits ^= bits >> 15;
      return float(bits & 1023u) / 1023.f;
    };
    float blobX[8], blobY[8];
    for (int corner = 0; corner < 8; ++corner) {
      float angle = corner * 0.78539816f + (warp(corner + 8) - .5f) * .3f;
      float radius = .55f + .45f * warp(corner);
      blobX[corner] = x + std::cos(angle) * radius * 8.2f * dotScaleX;
      blobY[corner] = y + std::sin(angle) * radius * 7.f * dotScaleY;
    }
    nvgBeginPath(args.vg);
    nvgMoveTo(args.vg, blobX[0], blobY[0]);
    for (int corner = 0; corner < 8; ++corner) {
      int prev = (corner + 7) % 8, next = (corner + 1) % 8;
      int after = (corner + 2) % 8;
      nvgBezierTo(args.vg, blobX[corner] + (blobX[next] - blobX[prev]) * .18f,
                  blobY[corner] + (blobY[next] - blobY[prev]) * .18f,
                  blobX[next] - (blobX[after] - blobX[corner]) * .18f,
                  blobY[next] - (blobY[after] - blobY[corner]) * .18f,
                  blobX[next], blobY[next]);
    }
    nvgClosePath(args.vg);
    nvgFillColor(args.vg, nvgRGB(220, 222, 220));
    nvgFill(args.vg);
    nvgStrokeColor(args.vg, nvgRGB(0, 0, 0));
    nvgStrokeWidth(args.vg, .65f);
    nvgStroke(args.vg);
  }
  void step() override {
    if (module)
      for (int i = 0; i < 16; ++i) {
        unsigned event = module->startBlink[i].load(std::memory_order_relaxed);
        if (event != lastStartBlink[i]) {
          lastStartBlink[i] = event;
          startBlinkTime[i] = glfwGetTime();
        }
      }

    auto* draggedKnob =
        dynamic_cast<app::Knob*>(APP->event->getDraggedWidget());
    bool movingKnob = dragVoice >= 0 ||
                      (module && draggedKnob && draggedKnob->module == module);
    bool zoomed =
        module && module->params[ComputerscarePhlooper::ZOOM].getValue() > .5f;
    if (!zoomed && !movingKnob) {
      zoomRange = {-.06f, 1.06f};
      if (module) {
        int count =
            clamp(int(module->params[ComputerscarePhlooper::COUNT].getValue()),
                  1, 16);
        for (int i = 0; i < count; ++i) {
          Vec region = requestedRegion(i);
          zoomRange.start = std::min(zoomRange.start, region.x - .06f);
          zoomRange.end = std::max(zoomRange.end, region.y + .06f);
        }
      }
    } else if (zoomed && !movingKnob) {
      std::array<phlooper::TimeRange, 16> regions{};
      int count = clamp(
          int(module->params[ComputerscarePhlooper::COUNT].getValue()), 1, 16);
      for (int i = 0; i < count; ++i) {
        Vec region = requestedRegion(i);
        regions[i] = {region.x, region.y};
      }
      zoomRange = phlooper::fitLoopZoom(regions, count);
      if (zoomRange.start == 0.f && zoomRange.end == 1.f) {
        zoomRange = {-.06f, 1.06f};
        for (int i = 0; i < count; ++i) {
          zoomRange.start = std::min(zoomRange.start, regions[i].start - .06f);
          zoomRange.end = std::max(zoomRange.end, regions[i].end + .06f);
        }
      }
    }
    waveformRange = ComputerscarePhlooper::packRange(zoomRange);
    if (module)
      module->waveformRange.store(waveformRange, std::memory_order_release);
    int count =
        module
            ? clamp(
                  int(module->params[ComputerscarePhlooper::COUNT].getValue()),
                  1, 16)
        : preview ? preview->count
                  : 2;
    unsigned externalMute = 0, solo = 0;
    if (module) {
      externalMute = module->gates(ComputerscarePhlooper::MUTE_GATE);
      if (module->params[ComputerscarePhlooper::MUTE].getValue() > .5f)
        externalMute = 65535u;
      for (int i = 0; i < count; ++i)
        if (module->params[ComputerscarePhlooper::LOOP_SOLO + i].getValue() >
            .5f)
          solo |= 1u << i;
      if (solo) externalMute |= ((1u << count) - 1u) & ~solo;
    }
    float row = (box.size.y - 12.f) / count;
    float height = std::min(12.f, row - .7f);
    for (int i = 0; i < 16; ++i)
      for (int j = 0; j < 4; ++j) {
        if (!transport[i][j]) continue;
        transport[i][j]->externallyActive =
            j == 0 && (externalMute & (1u << i));
        transport[i][j]->visible = showTransport() && i < count;
        transport[i][j]->box =
            Rect(Vec(3 + j * 10, 6 + row * (i + .5f) - height * .5f),
                 Vec(9, height));
      }
    widget::Widget::step();
  }
  void draw(const DrawArgs& args) override {
    phlooper::drawDisplayFrame(args.vg, box.size);
    nvgBeginPath(args.vg);
    nvgRect(args.vg, 0, 0, box.size.x, box.size.y);
    nvgFillColor(args.vg, nvgRGB(13, 29, 28));
    nvgFill(args.vg);
    int count =
        module
            ? clamp(
                  int(module->params[ComputerscarePhlooper::COUNT].getValue()),
                  1, 16)
        : preview ? preview->count
                  : 2;
    unsigned soloMask = 0;
    for (int i = 0; module && i < count; ++i)
      if (module->params[ComputerscarePhlooper::LOOP_SOLO + i].getValue() > .5f)
        soloMask |= 1u << i;
    unsigned muteMask =
        module ? module->gates(ComputerscarePhlooper::MUTE_GATE) : 0;
    if (module && module->params[ComputerscarePhlooper::MUTE].getValue() > .5f)
      muteMask = 65535u;
    unsigned pauseMask =
        module ? module->gates(ComputerscarePhlooper::STOP_GATE) : 0;
    float rowHeight = (box.size.y - 12.f) / count;
    float dotScaleY = std::min(1.f, rowHeight * .36f / 7.f);
    float dotScaleX = std::max(.65f, dotScaleY);
    float tickHeight = rowHeight * .46f;
    float lineWidth = std::min(4.f, rowHeight * .45f);
    // Playback positions wrap; loop brackets retain the region’s full extent.
    auto xAt = [&](float position) {
      return visualX(phlooper::zoomPoint(position, zoomRange));
    };
    for (int i = 0; i < count; ++i) {
      Vec requested = requestedRegion(i);
      float y = 6.f + rowHeight * (i + .5f);
      if (module) {
        unsigned bit = 1u << i;
        bool soloed = soloMask & bit;
        bool muted =
            (muteMask & bit) ||
            module->params[ComputerscarePhlooper::LOOP_MUTE + i].getValue() >
                .5f ||
            (soloMask && !soloed);
        bool paused =
            (pauseMask & bit) ||
            module->params[ComputerscarePhlooper::LOOP_PAUSE + i].getValue() >
                .5f ||
            module->params[ComputerscarePhlooper::STOP].getValue() > .5f;
        if (muted || soloed || paused) {
          nvgBeginPath(args.vg);
          nvgRect(args.vg, 1.f, y - rowHeight * .5f + .35f, box.size.x - 2.f,
                  rowHeight - .7f);
          nvgFillColor(args.vg, muted    ? nvgRGBA(154, 46, 52, 72)
                                : soloed ? nvgRGBA(47, 104, 180, 82)
                                         : nvgRGBA(157, 164, 157, 26));
          nvgFill(args.vg);
        }
      }
      nvgSave(args.vg);
      nvgIntersectScissor(args.vg, visualLeft(), 0.f, box.size.x - visualLeft(),
                          box.size.y);
      float start = module ? module->starts[i].load() : requested.x;
      if (module || preview) {
        nvgBeginPath(args.vg);
        float amplitude = std::max(.5f, rowHeight * .5f - .45f);
        for (int bin = 0; bin < phlooper::waveformBins; ++bin) {
          if (module && module->waveform[i].range[bin].load(
                            std::memory_order_acquire) != waveformRange)
            continue;
          float x = visualLeft() + (box.size.x - visualLeft()) *
                                       ((bin + .5f) / phlooper::waveformBins);
          auto sample = preview
                            ? preview->sampleWaveform(
                                  zoomRange.start +
                                  (zoomRange.end - zoomRange.start) *
                                      ((bin + .5f) / phlooper::waveformBins))
                            : phlooper::WaveformBin{};
          float low =
              module
                  ? module->waveform[i].low[bin].load(std::memory_order_relaxed)
                  : sample.low;
          float high = module ? module->waveform[i].high[bin].load(
                                    std::memory_order_relaxed)
                              : sample.high;
          nvgMoveTo(args.vg, x,
                    y - phlooper::waveformAmplitude(high) * amplitude);
          nvgLineTo(args.vg, x,
                    y - phlooper::waveformAmplitude(low) * amplitude);
        }
        nvgStrokeColor(args.vg, nvgRGBA(111, 169, 151, 190));
        nvgStrokeWidth(args.vg, .8f);
        nvgStroke(args.vg);
      }
      if (module && module->frames.load() > 0) {
        unsigned marks = module->clockMarkCount.load(std::memory_order_acquire);
        bool synthetic =
            marks == 0 && module->recordedBeatFrames.load() <= 0.f &&
            module->params[ComputerscarePhlooper::MODE].getValue() == 3.f;
        if (synthetic) marks = 4;
        for (unsigned mark = 0; mark < marks; ++mark) {
          float phase = synthetic ? float(mark) / 4.f
                                  : module->clockMarks[mark].load() /
                                        module->frames.load();
          for (int repeat = -1; repeat <= 1; ++repeat) {
            float unit = (phase + repeat - zoomRange.start) /
                         (zoomRange.end - zoomRange.start);
            if (unit < 0.f || unit > 1.f) continue;
            float x = visualLeft() + unit * (box.size.x - visualLeft());
            nvgBeginPath(args.vg);
            nvgMoveTo(args.vg, x, y - rowHeight * .38f);
            nvgLineTo(args.vg, x, y + rowHeight * .38f);
            nvgStrokeColor(args.vg, nvgRGBA(186, 166, 211, 115));
            nvgStrokeWidth(args.vg, .6f);
            nvgStroke(args.vg);
          }
        }
      }
      if (module) {
        auto& visual = module->writeVisual[i];
        int kind = visual.kind.load(std::memory_order_relaxed);
        float base = visual.base.load(std::memory_order_relaxed);
        float period = visual.period.load(std::memory_order_relaxed);
        float from = visual.from.load(std::memory_order_relaxed);
        float extent = visual.extent.load(std::memory_order_relaxed);
        bool recordingNow =
            module->recordVisual.load(std::memory_order_relaxed) & (1u << i);
        bool erasingNow =
            module->eraseVisual.load(std::memory_order_relaxed) & (1u << i);
        if (extent > 0.f &&
            ((kind == 1 && recordingNow) || (kind == 2 && erasingNow))) {
          auto stroke = [&](float left, float right) {
            drawSpan(args, left, right, y, lineWidth + .6f,
                     kind == 2 ? nvgRGB(235, 208, 70) : nvgRGB(232, 69, 67));
          };
          if (extent >= period)
            stroke(base, base + period);
          else {
            stroke(from, std::min(from + extent, base + period));
            if (from + extent > base + period)
              stroke(base, from + extent - period);
          }
        }
      }
      float position = module    ? module->positions[i].load()
                       : preview ? preview->position(i)
                                 : start + i * .1f;
      float x = xAt(wrapWav(position));
      drawTracker(args, i, x, y, dotScaleX, dotScaleY);
      drawLoopMarker(args, markerX(requested.x, requested.x), y, tickHeight,
                     true, pointColor(i, true));
      drawLoopMarker(args, markerX(requested.x, requested.y), y, tickHeight,
                     false, pointColor(i, false));
      drawOriginalMarkers(args, i, y, tickHeight);
      nvgRestore(args.vg);
    }
    // Mark both source boundaries inside the repeated waveform padding.
    nvgSave(args.vg);
    nvgIntersectScissor(args.vg, visualLeft(), 0.f, box.size.x - visualLeft(),
                        box.size.y);
    nvgBeginPath(args.vg);
    for (float boundary : {0.f, 1.f}) {
      nvgMoveTo(args.vg, visualX(boundary), 3.f);
      nvgLineTo(args.vg, visualX(boundary), box.size.y - 3.f);
    }
    nvgStrokeColor(args.vg, nvgRGBA(205, 213, 205, 140));
    nvgStrokeWidth(args.vg, .8f);
    nvgStroke(args.vg);
    nvgRestore(args.vg);
    widget::Widget::draw(args);
  }
  void drawLayer(const DrawArgs& args, int layer) override {
    if (layer == 1 && !args.fb && module) {
      int count = clamp(
          int(module->params[ComputerscarePhlooper::COUNT].getValue()), 1, 16);
      float row = (box.size.y - 12.f) / count;
      auto xAt = [&](float position) {
        return visualX(phlooper::zoomPoint(position, zoomRange));
      };
      nvgSave(args.vg);
      nvgIntersectScissor(args.vg, visualLeft(), 0.f, box.size.x - visualLeft(),
                          box.size.y);
      nvgGlobalCompositeOperation(args.vg, NVG_SOURCE_OVER);
      auto stroke = [&](float left, float right, float y, NVGcolor color) {
        drawSpan(args, left, right, y, std::min(4.f, row * .45f), color);
      };
      for (int i = 0; i < count; ++i) {
        float y = 6.f + row * (i + .5f);
        auto& visual = module->writeVisual[i];
        int kind = visual.kind.load(std::memory_order_relaxed);
        unsigned active =
            kind == 1 ? module->recordVisual.load(std::memory_order_relaxed)
                      : module->eraseVisual.load(std::memory_order_relaxed);
        if (kind && (active & (1u << i))) {
          float base = visual.base.load(), period = visual.period.load();
          float from = visual.from.load(), extent = visual.extent.load();
          NVGcolor color =
              kind == 1 ? nvgRGB(232, 69, 67) : nvgRGB(235, 208, 70);
          if (extent >= period)
            stroke(base, base + period, y, color);
          else {
            stroke(from, std::min(from + extent, base + period), y, color);
            if (from + extent > base + period)
              stroke(base, from + extent - period, y, color);
          }
        }
        float x = xAt(wrapWav(module->positions[i].load()));
        nvgGlobalCompositeOperation(args.vg, NVG_SOURCE_OVER);
        Vec requested = requestedRegion(i);
        float scaleY = std::min(1.f, row * .36f / 7.f);
        drawTracker(args, i, x, y, std::max(.65f, scaleY), scaleY);
        drawLoopMarker(args, markerX(requested.x, requested.x), y, row * .46f,
                       true, pointColor(i, true));
        drawLoopMarker(args, markerX(requested.x, requested.y), y, row * .46f,
                       false, pointColor(i, false));
        drawOriginalMarkers(args, i, y, row * .46f);
      }
      nvgRestore(args.vg);
    }
    widget::Widget::drawLayer(args, layer);
  }
};
struct PhlooperTiming : widget::TransparentWidget {
  std::shared_ptr<const phlooper::BrowserPreview> preview;
  ComputerscarePhlooper* module = nullptr;
  void draw(const DrawArgs& args) override {
    auto font =
        APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, 8.5f);
    nvgFillColor(args.vg, nvgRGB(15, 42, 36));
    float base = module    ? module->frames.load() / 48000.f
                 : preview ? preview->seconds
                           : 0.f;
    float length = module
                       ? module->snappedMainValue(ComputerscarePhlooper::LENGTH)
                   : preview ? preview->length
                             : 1.f;
    nvgText(args.vg, 0, 7, string::f("Base: %.2fs", base).c_str(), nullptr);
    nvgText(args.vg, 0, 19, string::f("Loop: %.2fs", base * length).c_str(),
            nullptr);
  }
};
struct PhlooperBackplate : widget::TransparentWidget {
  void draw(const DrawArgs& args) override {
    nvgBeginPath(args.vg);
    nvgRect(args.vg, 0, 0, box.size.x, box.size.y);
    nvgFillColor(args.vg, nvgRGB(222, 222, 222));
    nvgFill(args.vg);
    widget::TransparentWidget::draw(args);
  }
};
// Rack draws cables on layer 3 after module lights. A rack-level sibling
// placed after the cable container keeps shortcut badges above the cables.
struct PhlooperShortcutOverlay : widget::TransparentWidget {
  std::weak_ptr<std::function<void(const DrawArgs&)>> drawShortcuts;
  void step() override {
    if (drawShortcuts.expired()) requestDelete();
    widget::TransparentWidget::step();
  }
  void drawLayer(const DrawArgs& args, int layer) override {
    if (layer == 3)
      if (auto draw = drawShortcuts.lock()) (*draw)(args);
  }
};
struct PhlooperViewButton : computerscare::ReturnToNormalButton {
  std::string caption;
  bool pressed = false;
  std::string label() override { return caption; }
  bool isPressed() override { return pressed; }
};
struct ComputerscarePhlooperWidget : ModuleWidget {
  computerscare::VisualPanelMode visualMode;
  computerscare::VisualPanelBackdrop* compactBackdrop = nullptr;
  computerscare::ReturnToNormalButton* normalButton = nullptr;
  PhlooperView* waveView = nullptr;
  widget::Widget* fullDecor = nullptr;
  void draw(const DrawArgs& args) override {
    ModuleWidget::draw(args);
    visualMode.drawLabels(args);
  }
  void updateVisualMode() {
    bool compact =
        module && static_cast<ComputerscarePhlooper*>(module)->compactUi;
    visualMode.set(this, compact,
                   {compactBackdrop, fullDecor, waveView, normalButton});
    if (compact) {
      box.size.x = visualMode.normalWidth;
      compactBackdrop->box.size = box.size;
      fullDecor->box.pos.x = box.size.x - 25;
      waveView->box = Rect(Vec(5, 2), Vec(box.size.x - 31, 375));
      normalButton->box.pos = Vec(box.size.x - 27, 2);
      for (auto& original : visualMode.rail.ports) {
        auto* port = original.port;
        float y;
        if (port->type == engine::Port::OUTPUT) {
          const int order[] = {2, 3, 0, 1};
          y = 304.f + order[port->portId] * 17.f;
        } else {
          int index = port->portId;
          if (index == ComputerscarePhlooper::VCA_CV)
            index = 2;
          else if (index >= 2 && index < ComputerscarePhlooper::VCA_CV)
            ++index;
          y = 32.f + index * 17.f;
        }
        port->box.pos = Vec(box.size.x - 12, y) - port->box.size * .5f;
      }
    }
  }
  std::shared_ptr<const phlooper::BrowserPreview> preview;
  SmoothKnob* previewKnobs[3]{};
  ComputerscareMeterSignal previewMeters[2];
  std::shared_ptr<std::function<void(const DrawArgs&)>> shortcutDraw;
  void drawShortcuts(const DrawArgs& args) {
    if (args.fb || !module || !APP->window->win ||
        glfwGetKey(APP->window->win, GLFW_KEY_GRAVE_ACCENT) != GLFW_PRESS)
      return;
    auto belongsToModule = [this](widget::Widget* widget) {
      for (auto* current = widget; current; current = current->parent)
        if (current == this) return true;
      return false;
    };
    bool active = belongsToModule(APP->event->getHoveredWidget()) ||
                  belongsToModule(APP->event->getSelectedWidget()) ||
                  belongsToModule(APP->event->getDraggedWidget()) ||
                  APP->scene->rack->isSelected(this);
    if (!active) return;
    auto font =
        APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
    if (!font) return;
    if (static_cast<ComputerscarePhlooper*>(module)->compactUi) {
      nvgSave(args.vg);
      nvgBeginPath(args.vg);
      nvgRect(args.vg, 36, 35, 225, 146);
      nvgFillColor(args.vg, nvgRGBA(13, 29, 28, 235));
      nvgFill(args.vg);
      nvgFontFaceId(args.vg, font->handle);
      nvgFontSize(args.vg, 12);
      nvgFillColor(args.vg, nvgRGB(220, 243, 228));
      nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      const char* lines[] = {"[space] Stop   [m] Mute   [h] Hold",
                             "[r] Record   [e] Erase   [t] Restart",
                             "[z] Zoom   [c] Per-loop controls",
                             "[w] Monitor input (hold)", "[escape] Small view"};
      for (int i = 0; i < 5; ++i)
        nvgText(args.vg, 44, 46 + i * 25, lines[i], nullptr);
      nvgRestore(args.vg);
      return;
    }
    const int ids[] = {
        ComputerscarePhlooper::STOP,  ComputerscarePhlooper::MUTE,
        ComputerscarePhlooper::HOLD,  ComputerscarePhlooper::RECORD,
        ComputerscarePhlooper::ERASE, ComputerscarePhlooper::RESTART,
        ComputerscarePhlooper::ZOOM,  ComputerscarePhlooper::SHOW_TRANSPORT,
        ComputerscarePhlooper::MIX};
    const char* keys[] = {"[space]", "[m]", "[h]", "[r]", "[e]",
                          "[t]",     "[z]", "[c]", "[w]"};
    nvgSave(args.vg);
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, 12.f);
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    for (int i = 0; i < 9; ++i) {
      auto* control = getParam(ids[i]);
      if (!control || !control->visible) continue;
      float x = control->box.pos.x + control->box.size.x - 2.f;
      float y = control->box.pos.y + 1.f;
      float width =
          nvgTextBounds(args.vg, 0, 0, keys[i], nullptr, nullptr) + 8.f;
      nvgBeginPath(args.vg);
      nvgRoundedRect(args.vg, x - width * .5f, y - 8.f, width, 16.f, 3.f);
      nvgFillColor(args.vg, nvgRGBA(13, 29, 28, 185));
      nvgFill(args.vg);
      nvgFillColor(args.vg, nvgRGB(220, 243, 228));
      nvgText(args.vg, x, y, keys[i], nullptr);
    }
    nvgRestore(args.vg);
  }
  bool monitorKeyHeld = false;
  float monitorPreviousMix = 0.f;
  void releaseMonitorKey() {
    if (module && monitorKeyHeld)
      module->params[ComputerscarePhlooper::MIX].setValue(monitorPreviousMix);
    monitorKeyHeld = false;
  }
  bool eraseKeyHeld = false;
  bool restartKeyHeld = false;
  void step() override {
    if (auto* m = dynamic_cast<ComputerscarePhlooper*>(module)) {
      m->collectRetiredStorage();
      m->expandLoops(clamp(
          int(m->params[ComputerscarePhlooper::COUNT].getValue()), 1, 16));
    }
    updateVisualMode();
    if (module && parent && !shortcutDraw) {
      shortcutDraw = std::make_shared<std::function<void(const DrawArgs&)>>(
          [this](const DrawArgs& args) {
            nvgSave(args.vg);
            Vec offset = getRelativeOffset(Vec(), APP->scene->rack);
            nvgTranslate(args.vg, offset.x, offset.y);
            drawShortcuts(args);
            nvgRestore(args.vg);
          });
      auto* overlay = new PhlooperShortcutOverlay;
      overlay->drawShortcuts = shortcutDraw;
      APP->scene->rack->addChild(overlay);
    }
    if (module && APP->window->win) {
      if (monitorKeyHeld &&
          glfwGetKey(APP->window->win, GLFW_KEY_W) != GLFW_PRESS)
        releaseMonitorKey();
      if (eraseKeyHeld &&
          glfwGetKey(APP->window->win, GLFW_KEY_E) != GLFW_PRESS) {
        module->params[ComputerscarePhlooper::ERASE].setValue(0.f);
        eraseKeyHeld = false;
      }
      if (restartKeyHeld &&
          glfwGetKey(APP->window->win, GLFW_KEY_T) != GLFW_PRESS) {
        module->params[ComputerscarePhlooper::RESTART].setValue(0.f);
        restartKeyHeld = false;
      }
    }
    ModuleWidget::step();
    if (preview) {
      const float values[] = {preview->start, preview->length,
                              .5f + preview->offset * preview->seconds / .2f};
      for (int i = 0; i < 3; ++i) {
        auto* knob = previewKnobs[i];
        if (!knob) continue;
        float angle =
            math::rescale(values[i], 0.f, 1.f, knob->minAngle, knob->maxAngle);
        Vec center = knob->sw->box.getCenter();
        knob->tw->identity();
        knob->tw->translate(center);
        knob->tw->rotate(angle);
        knob->tw->translate(center.neg());
        knob->fb->setDirty();
      }
    }
  }
  void onHoverKey(const event::HoverKey& e) override {
    if (module && e.key == GLFW_KEY_W && e.action == GLFW_RELEASE &&
        monitorKeyHeld) {
      releaseMonitorKey();
      e.consume(this);
      return;
    }
    if (module && !e.isConsumed() && !(e.mods & RACK_MOD_MASK) &&
        e.key == GLFW_KEY_W) {
      if (e.action == GLFW_PRESS && !monitorKeyHeld) {
        monitorPreviousMix =
            module->params[ComputerscarePhlooper::MIX].getValue();
        monitorKeyHeld = true;
        module->params[ComputerscarePhlooper::MIX].setValue(0.f);
      }
      e.consume(this);
      return;
    }
    if (!module || e.isConsumed() || (e.mods & RACK_MOD_MASK)) {
      ModuleWidget::onHoverKey(e);
      return;
    }
    if (e.key == GLFW_KEY_ESCAPE && e.action == GLFW_PRESS &&
        static_cast<ComputerscarePhlooper*>(module)->compactUi) {
      static_cast<ComputerscarePhlooper*>(module)->compactUi = false;
      e.consume(this);
      return;
    }
    int param = -1;
    bool momentary = false;
    switch (e.key) {
      case GLFW_KEY_SPACE:
        param = ComputerscarePhlooper::STOP;
        break;
      case GLFW_KEY_Z:
        param = ComputerscarePhlooper::ZOOM;
        break;
      case GLFW_KEY_C:
        param = ComputerscarePhlooper::SHOW_TRANSPORT;
        break;
      case GLFW_KEY_M:
        param = ComputerscarePhlooper::MUTE;
        break;
      case GLFW_KEY_H:
        param = ComputerscarePhlooper::HOLD;
        break;
      case GLFW_KEY_R:
        param = ComputerscarePhlooper::RECORD;
        break;
      case GLFW_KEY_E:
        param = ComputerscarePhlooper::ERASE;
        momentary = true;
        break;
      case GLFW_KEY_T:
        param = ComputerscarePhlooper::RESTART;
        momentary = true;
        break;
      default:
        ModuleWidget::onHoverKey(e);
        return;
    }
    if (e.action == GLFW_PRESS) {
      if (momentary) {
        module->params[param].setValue(1.f);
        if (param == ComputerscarePhlooper::ERASE)
          eraseKeyHeld = true;
        else
          restartKeyHeld = true;
      } else {
        auto* change = new history::ParamChange;
        change->name = module->getParamQuantity(param)->getLabel();
        change->moduleId = module->id;
        change->paramId = param;
        change->oldValue = module->params[param].getValue();
        change->newValue = change->oldValue > .5f ? 0.f : 1.f;
        module->params[param].setValue(change->newValue);
        APP->history->push(change);
      }
    } else if (momentary && e.action == GLFW_RELEASE) {
      module->params[param].setValue(0.f);
      if (param == ComputerscarePhlooper::ERASE)
        eraseKeyHeld = false;
      else
        restartKeyHeld = false;
    }
    e.consume(this);
  }
  ComputerscarePhlooperWidget(ComputerscarePhlooper* module) {
    setModule(module);
    visualMode.labelFor = [](app::PortWidget* p) {
      const char* inputs[] = {"Audio L",    "Audio R", "Record", "Erase",
                              "Restart",    "Mute",    "Stop",   "Start",
                              "Length",     "Offset",  "Hold",   "Speed",
                              "Record mix", "Out mix", "VCA",    "Clock"};
      const char* outputs[] = {"Out L", "Out R", "EOC", "Phase"};
      return std::string(p->type == engine::Port::INPUT ? inputs[p->portId]
                                                        : outputs[p->portId]);
    };

    if (!module)
      preview = std::make_shared<phlooper::BrowserPreview>(
          random::uniform(), random::uniform(), random::uniform(),
          random::uniform(), random::uniform(), random::uniform(),
          random::uniform());
    box.size = Vec(330, 380);
    auto* backplate = new PhlooperBackplate;
    backplate->box.size = box.size;
    addChild(backplate);
    auto block = [&](Rect bounds, float depth, float distortion, unsigned seed,
                     int grey) {
      auto* plaque = new phlooper::WarpedBlock;
      plaque->configure(bounds, depth, distortion, seed,
                        nvgRGB(grey, grey, grey));
      backplate->addChild(plaque);
    };
    block(Rect(Vec(9, 3), Vec(156, 31)), 4.f, .9f, 11, 205);
    block(Rect(Vec(174, 3), Vec(147, 31)), 4.f, 1.3f, 12, 210);
    block(Rect(Vec(9, 176), Vec(312, 78)), 4.f, 2.5f, 13, 236);
    block(Rect(Vec(9, 256), Vec(312, 62)), 4.f, 1.7f, 14, 210);
    block(Rect(Vec(9, 318), Vec(145, 58)), 4.f, 1.8f, 15, 232);
    block(Rect(Vec(160, 318), Vec(169, 58)), 4.f, 2.2f, 16, 175);
    for (int i = 0; i < 2; ++i)
      block(Rect(Vec(i == 0 ? 18.f : 169.f, 321),
                 Vec(i == 0 ? 127.f : 143.f, 18)),
            2.5f, .9f, unsigned(17 + i), 205);
    auto* panel = new ComputerscareSVGPanel;
    panel->setBackground(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/panels/ComputerscarePhlooperPanel.svg")));
    addChild(panel);
    compactBackdrop = new computerscare::VisualPanelBackdrop;
    compactBackdrop->visible = false;
    addChild(compactBackdrop);
    auto* small = new PhlooperViewButton;
    small->caption = "Big";
    small->pressed = true;
    small->configure(25, 18, 3, 2, .7f, 198);
    small->textSize = 13.f;
    small->textInset = 2.f;
    normalButton = small;
    normalButton->visible = false;
    normalButton->action = [module]() {
      if (module) module->compactUi = false;
    };
    addChild(normalButton);
    fullDecor = new widget::Widget;
    fullDecor->visible = false;
    addChild(fullDecor);
    for (int i = 0; i < 2; ++i) {
      auto* plaque = new phlooper::WarpedBlock;
      plaque->configure(
          Rect(Vec(3, i ? 294.f : 22.f), Vec(21, i ? 70.f : 55.f)), 2.f, 1.f,
          91 + i, i ? nvgRGB(175, 175, 175) : nvgRGB(232, 232, 232));
      fullDecor->addChild(plaque);
    }
    auto* logo = new widget::SvgWidget;
    logo->setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-logo-normal.svg")));
    auto* logoTransform = new widget::TransformWidget;
    logoTransform->box.pos = Vec(3, 365);
    float logoScale =
        std::min(25.f / logo->box.size.x, 16.f / logo->box.size.y);
    logoTransform->scale(Vec(logoScale, logoScale));
    logoTransform->addChild(logo);
    fullDecor->addChild(logoTransform);
    auto* full = new PhlooperViewButton;
    full->caption = "Big";
    full->configure(35, 20, 3, 2, .7f, 199);
    full->textSize = 13.f;
    full->box.pos = Vec(288, 36);
    full->action = [module]() {
      if (module) module->compactUi = true;
    };
    addChild(full);
    auto* view = new PhlooperView;
    waveView = view;
    view->module = module;
    view->preview = preview;
    view->box = Rect(Vec(7, 58), Vec(316, 112));
    const int transportParams[] = {ComputerscarePhlooper::LOOP_MUTE,
                                   ComputerscarePhlooper::LOOP_SOLO,
                                   ComputerscarePhlooper::LOOP_PAUSE,
                                   ComputerscarePhlooper::LOOP_DIRECTION};
    const char* letters[] = {"M", "S", "P", "F"};
    for (int i = 0; i < 16; ++i)
      for (int j = 0; j < 4; ++j) {
        auto* button = createParam<PhlooperTransportButton>(
            Vec(), module, transportParams[j] + i);
        button->letter = letters[j];
        button->directionButton = j == 3;
        view->transport[i][j] = button;
        view->addChild(button);
      }
    addChild(view);
    auto buttonWidth = [&](const char* caption) {
      auto font = APP->window->loadFont(
          asset::plugin(pluginInstance, "res/fonts/Oswald-Regular.ttf"));
      if (!font) return 48.f;
      nvgSave(APP->window->vg);
      nvgFontFaceId(APP->window->vg, font->handle);
      nvgFontSize(APP->window->vg, 13.f);
      float width = std::ceil(nvgTextBounds(APP->window->vg, 0.f, 0.f, caption,
                                            nullptr, nullptr)) +
                    12.f;
      nvgRestore(APP->window->vg);
      return width;
    };
    float modeWidth = std::max(
        buttonWidth("Length %"),
        std::max(buttonWidth("Length (ms)"), buttonWidth("Speed % mult")));
    float directionWidth =
        std::max(buttonWidth("Fwd / Rev"),
                 std::max(buttonWidth("Forward"), buttonWidth("Reverse")));
    float directionX = 12.f + modeWidth + 6.f;
    float controlsX = directionX + directionWidth + 6.f;
    float controlsWidth = buttonWidth("Ctrl");
    float zoomX = controlsX + controlsWidth + 6.f;
    float zoomWidth = buttonWidth("Zoom");
    auto* showControls = createParam<PhlooperButton>(
        Vec(controlsX, 36), module, ComputerscarePhlooper::SHOW_TRANSPORT);
    showControls->momentary = false;
    showControls->face.caption = "Ctrl";
    showControls->box.size = Vec(controlsWidth, 20);
    showControls->face.configure(controlsWidth, 20, 4.f, 3.f, 1.2f, 23);
    addParam(showControls);
    auto* timing = new PhlooperTiming;
    timing->module = module;
    timing->preview = preview;
    timing->box = Rect(Vec(181, 7), Vec(72, 24));
    addChild(timing);
    auto* loopSelector = new widget::Widget;
    loopSelector->box = Rect(Vec(246, 9), Vec(70, 20));
    addChild(loopSelector);
    for (int i = 0; i < 3; ++i) {
      auto* choice = new PhlooperChoice;
      choice->module = module;
      choice->preview = preview;
      choice->param = i == 0   ? ComputerscarePhlooper::COUNT
                      : i == 1 ? ComputerscarePhlooper::MODE
                               : ComputerscarePhlooper::LOOP_DIRECTION;
      choice->box = i == 0 ? Rect(Vec(0, 0), Vec(49, 20))
                    : i == 1
                        ? Rect(Vec(12, 36), Vec(modeWidth, 20))
                        : Rect(Vec(directionX, 36), Vec(directionWidth, 20));
      if (i == 0) {
        choice->textSize = 12.f;
      }
      choice->configure(choice->box.size.x, choice->box.size.y, 4.f, 4.f, 1.2f,
                        unsigned(i + 1));
      if (i == 0)
        loopSelector->addChild(choice);
      else
        addChild(choice);
    }
    auto* expansion = new PhlooperChoice;
    expansion->module = module;
    expansion->param = ComputerscarePhlooper::EXPANSION;
    expansion->box.pos = Vec(48, 0);
    expansion->showLabel = false;
    expansion->textSize = 10.f;
    expansion->configure(22, 20, 4.f, 3.f, 1.f, 4);
    loopSelector->addChild(expansion);
    auto* zoom = createParam<PhlooperButton>(Vec(zoomX, 36), module,
                                             ComputerscarePhlooper::ZOOM);
    zoom->momentary = false;
    zoom->face.caption = "Zoom";
    zoom->box.size = Vec(zoomWidth, 20);
    zoom->face.configure(zoomWidth, 20, 4.f, 3.f, 1.2f, 24);
    addParam(zoom);
    float alignWidth = buttonWidth("Ends");
    auto* align =
        createParam<PhlooperButton>(Vec(zoomX + zoomWidth + 6.f, 36), module,
                                    ComputerscarePhlooper::ALIGN_END);
    align->momentary = false;
    align->face.caption = "Ends";
    align->box.size = Vec(alignWidth, 20);
    align->face.configure(alignWidth, 20, 4.f, 3.f, 1.2f, 25);
    addParam(align);
    float shotWidth = buttonWidth("1-shot");
    auto* shot = createParam<PhlooperButton>(
        Vec(zoomX + zoomWidth + alignWidth + 12.f, 36), module,
        ComputerscarePhlooper::ONE_SHOT);
    shot->momentary = false;
    shot->face.caption = "1-shot";
    shot->box.size = Vec(shotWidth, 20);
    shot->face.configure(shotWidth, 20, 4.f, 3.f, 1.2f, 26);
    addParam(shot);
    for (int i = 0; i < 2; ++i) {
      auto* meter = new ComputerscareMeter;
      meter->signal =
          module ? (i == 0 ? &module->inputMeter : &module->outputMeter)
                 : &previewMeters[i];
      if (!module) {
        float level = .15f + 2.9f * random::uniform();
        previewMeters[i].level = level;
        previewMeters[i].peak = level + .35f + 1.2f * random::uniform();
      }
      meter->label = "";
      meter->shapeSeed = random::u32();
      meter->box = Rect(Vec(i == 0 ? 21.f : 172.f, 324),
                        Vec(i == 0 ? 119.f : 135.f, 12));
      addChild(meter);
    }
    const int knobs[] = {
        ComputerscarePhlooper::START,   ComputerscarePhlooper::LENGTH,
        ComputerscarePhlooper::OFFSET,  ComputerscarePhlooper::SPEED,
        ComputerscarePhlooper::REC_MIX, ComputerscarePhlooper::MIX};
    for (int i = 0; i < 6; ++i) {
      auto* knob = createParamCentered<SmoothKnob>(Vec(35 + i * 52, 195),
                                                   module, knobs[i]);
      addParam(knob);
      if (i < 3) previewKnobs[i] = knob;
    }
    const int buttons[] = {
        ComputerscarePhlooper::RECORD,  ComputerscarePhlooper::ERASE,
        ComputerscarePhlooper::RESTART, ComputerscarePhlooper::STOP,
        ComputerscarePhlooper::MUTE,    ComputerscarePhlooper::HOLD};
    const int controlInputs[] = {
        ComputerscarePhlooper::REC_GATE,     ComputerscarePhlooper::ERASE_GATE,
        ComputerscarePhlooper::RESTART_TRIG, ComputerscarePhlooper::STOP_GATE,
        ComputerscarePhlooper::MUTE_GATE,    ComputerscarePhlooper::HOLD_GATE};
    for (int i = 0; i < 6; ++i) {
      float x = i == 0 ? 35.f : 113.f + (i - 1) * 44.5f;
      auto* b =
          createParamCentered<PhlooperButton>(Vec(x, 271), module, buttons[i]);
      if (i > 0) {
        float width = i == 2 ? 38.f : 34.f;
        b->box.size.x = width;
        b->box.pos.x = x - width * .5f;
        b->face.configure(width, 20, 4.f, 3.f, 1.2f, unsigned(i + 4));
      }
      b->momentary = i == 1 || i == 2;
      const char* captions[] = {"Record", "Erase", "Restart",
                                "Stop",   "Mute",  "Hold"};
      b->face.caption = captions[i];
      b->face.shapeSeed = unsigned(i + 4);
      addParam(b);
      if (i < 6)
        addInput(createInputCentered<JackLargePointingDown>(Vec(x, 295), module,
                                                            controlInputs[i]));
    }
    addParam(createParamCentered<PhlooperClockKnob>(
        Vec(78, 269), module, ComputerscarePhlooper::CLOCK_RATIO));
    addInput(createInputCentered<JackSmallPointingDown>(
        Vec(78, 299), module, ComputerscarePhlooper::WRITE_CLOCK));
    auto* recordIndicator = new PhlooperRecordIndicator;
    recordIndicator->module = module;
    recordIndicator->box.pos = Vec(53, 261);
    addChild(recordIndicator);
    const int regionInputs[] = {
        ComputerscarePhlooper::START_CV,   ComputerscarePhlooper::LENGTH_CV,
        ComputerscarePhlooper::OFFSET_CV,  ComputerscarePhlooper::SPEED_CV,
        ComputerscarePhlooper::REC_MIX_CV, ComputerscarePhlooper::OUT_MIX_CV};
    for (int i = 0; i < 6; ++i)
      addInput(createInputCentered<JackLargePointingDown>(
          Vec(35 + i * 52, 232), module, regionInputs[i]));
    addParam(createParamCentered<SmallKnob>(Vec(97, 352), module,
                                            ComputerscarePhlooper::INPUT_GAIN));
    addParam(createParamCentered<SmallKnob>(
        Vec(247, 352), module, ComputerscarePhlooper::OUTPUT_GAIN));
    addInput(createInputCentered<JackLargePointingDown>(
        Vec(133, 352), module, ComputerscarePhlooper::VCA_CV));
    const float inputX[] = {35.f, 70.f};
    const int audioInputs[] = {ComputerscarePhlooper::LEFT,
                               ComputerscarePhlooper::RIGHT};
    for (int i = 0; i < 2; ++i) {
      if (i == 1)
        addInput(createInputCentered<JackLargePointingUp>(
            Vec(inputX[i], 352), module, audioInputs[i]));
      else
        addInput(createInputCentered<JackLargePointingDown>(
            Vec(inputX[i], 352), module, audioInputs[i]));
    }
    addOutput(createOutputCentered<JackLargePointingDown>(
        Vec(213, 352), module, ComputerscarePhlooper::PHASE));
    const float outputX[] = {275.f, 303.f, 184.f};
    const int audioOutputs[] = {ComputerscarePhlooper::OUT_L,
                                ComputerscarePhlooper::OUT_R,
                                ComputerscarePhlooper::EOC};
    for (int i = 0; i < 3; ++i) {
      if (i == 1)
        addOutput(createOutputCentered<JackLargePointingDown>(
            Vec(outputX[i], 352), module, audioOutputs[i]));
      else
        addOutput(createOutputCentered<JackLargePointingUp>(
            Vec(outputX[i], 352), module, audioOutputs[i]));
    }
  }
  void onPathDrop(const event::PathDrop& e) override {
    auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
    if (m && !e.paths.empty()) {
      m->load(e.paths.front());
      e.consume(this);
    }
  }
  void appendContextMenu(Menu* menu) override {
    auto* m = dynamic_cast<ComputerscarePhlooper*>(module);
    if (!m) return;
    computerscare::appendVisualPanelMenu(
        menu, m->compactUi, [m](bool compact) { m->compactUi = compact; });
    menu->addChild(new MenuSeparator);
    menu->addChild(createSubmenuItem("Output", "", [m](Menu* submenu) {
      for (int value = 0; value < 2; ++value)
        submenu->addChild(createCheckMenuItem(
            value ? "Polyphonic" : "Mix", "",
            [m, value]() {
              return m->params[ComputerscarePhlooper::OUTPUT_MODE].getValue() ==
                     value;
            },
            [m, value]() {
              auto* change = new history::ParamChange;
              change->name = "Output mode";
              change->moduleId = m->id;
              change->paramId = ComputerscarePhlooper::OUTPUT_MODE;
              change->oldValue =
                  m->params[ComputerscarePhlooper::OUTPUT_MODE].getValue();
              change->newValue = float(value);
              m->params[ComputerscarePhlooper::OUTPUT_MODE].setValue(
                  float(value));
              APP->history->push(change);
            }));
    }));
    menu->addChild(createSubmenuItem("Overdub", "", [m](Menu* submenu) {
      for (int value = 0; value < 2; ++value)
        submenu->addChild(createCheckMenuItem(
            value ? "Add" : "Blend", "",
            [m, value]() {
              return m->params[ComputerscarePhlooper::OVERDUB].getValue() ==
                     value;
            },
            [m, value]() {
              auto* change = new history::ParamChange;
              change->name = "Overdub mode";
              change->moduleId = m->id;
              change->paramId = ComputerscarePhlooper::OVERDUB;
              change->oldValue =
                  m->params[ComputerscarePhlooper::OVERDUB].getValue();
              change->newValue = float(value);
              m->params[ComputerscarePhlooper::OVERDUB].setValue(float(value));
              APP->history->push(change);
            }));
    }));
    menu->addChild(createMenuItem("Import WAV to all loops…", "", [m]() {
      char* path = osdialog_file(OSDIALOG_OPEN, nullptr, nullptr, nullptr);
      if (path) {
        m->load(path);
        std::free(path);
        if (!m->error.empty())
          osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, m->error.c_str());
      }
    }));
    menu->addChild(createSubmenuItem("Export WAV", "", [m](Menu* submenu) {
      auto exportVoice = [m](int voice) {
        std::string filename =
            voice < 0 ? "phlooper.wav"
                      : "loop-" + std::to_string(voice + 1) + ".wav";
        char* path =
            osdialog_file(OSDIALOG_SAVE, nullptr, filename.c_str(), nullptr);
        if (path) {
          std::string destination = path;
          std::free(path);
          m->exportWavs(destination, voice);
        }
      };
      submenu->addChild(createMenuItem("All 16 loops (separate files)…", "",
                                       [exportVoice]() { exportVoice(-1); }));
      submenu->addChild(new MenuSeparator);
      for (int i = 0; i < 16; ++i)
        submenu->addChild(
            createMenuItem("Loop " + std::to_string(i + 1) + "…", "",
                           [exportVoice, i]() { exportVoice(i); }));
    }));
    menu->addChild(createMenuItem("Reset custom loop points", "", [m]() {
      auto* changes = new history::ComplexAction;
      changes->name = "Reset custom loop points";
      bool changed = false;
      for (int id = ComputerscarePhlooper::CUSTOM_START;
           id < ComputerscarePhlooper::CLOCK_RATIO; ++id) {
        float old = m->params[id].getValue();
        if (old == 0.f) continue;
        auto* change = new history::ParamChange;
        change->moduleId = m->id;
        change->paramId = id;
        change->oldValue = old;
        change->newValue = 0.f;
        m->params[id].setValue(0.f);
        changes->push(change);
        changed = true;
      }
      if (changed)
        APP->history->push(changes);
      else
        delete changes;
    }));
    menu->addChild(createMenuItem("Clear recording", "",
                                  [m]() { m->resetRequest = true; }));
  }
};
Model* modelComputerscarePhlooper =
    createModel<ComputerscarePhlooper, ComputerscarePhlooperWidget>(
        "computerscare-phlooper");
