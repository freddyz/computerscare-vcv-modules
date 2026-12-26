#include <osdialog.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <patch.hpp>
#include <plugin.hpp>
#include <tag.hpp>
#include <typeinfo>

#ifdef ARCH_MAC
#include <dispatch/dispatch.h>
#endif

#include "Beekapoo/drawing/BeekapooActionIcons.hpp"
#include "Beekapoo/drawing/BeekapooHeaderArt.hpp"
#include "Beekapoo/drawing/BeekapooHeaderTitle.hpp"
#include "Beekapoo/drawing/BeekapooHighlights.hpp"
#include "Beekapoo/drawing/BeekapooMembershipBadge.hpp"
#include "Beekapoo/editing/BeekapooMemberLayout.hpp"
#include "Beekapoo/editing/BeekapooRandomLocks.hpp"
#include "Beekapoo/editing/BeekapooShortcuts.hpp"
#include "Beekapoo/generation/BeekapooDefinitionJson.hpp"
#include "Beekapoo/generation/BeekapooGrowthCatalog.hpp"
#include "Beekapoo/generation/BeekapooModuleSets.hpp"
#include "Beekapoo/generation/BeekapooNameJson.hpp"
#include "Beekapoo/generation/BeekapooPatchPlanner.hpp"
#include "Beekapoo/generation/BeekapooProvenance.hpp"
#include "Beekapoo/panel/BeekapooAddCursor.hpp"
#include "Beekapoo/panel/BeekapooButton.hpp"
#include "Beekapoo/panel/BeekapooCompactLayout.hpp"
#include "Beekapoo/panel/BeekapooControlStrip.hpp"
#include "Beekapoo/panel/BeekapooCpuMeter.hpp"
#include "Beekapoo/panel/BeekapooCustomization.hpp"
#include "Beekapoo/panel/BeekapooGeometry.hpp"
#include "Beekapoo/panel/BeekapooKnob.hpp"
#include "Beekapoo/panel/BeekapooLabels.hpp"
#include "Beekapoo/panel/BeekapooLayout.hpp"
#include "Beekapoo/panel/BeekapooModuleLayout.hpp"
#include "Beekapoo/panel/BeekapooModuleNames.hpp"
#include "Beekapoo/panel/BeekapooParamLayout.hpp"
#include "Beekapoo/panel/BeekapooPortLayout.hpp"
#include "Beekapoo/panel/BeekapooPreferences.hpp"
#include "Beekapoo/panel/BeekapooSection.hpp"
#include "Beekapoo/patch/BeekapooExposurePlan.hpp"
#include "Beekapoo/sequence/BeekapooSequence.hpp"
#include "Blunch/BlunchRandomProgram.hpp"
#include "Computerscare.hpp"
#include "ComputerscareResizableHandle.hpp"
#include "DevWatcherToolbar.hpp"
#include "ModuleHistory.hpp"
#include "Phlooper/Block.hpp"
#include "Phlooper/Dropdown.hpp"
#include "components/ShortcutOverlay.hpp"

// Engine modules and cables stay in Rack; only their UI layout is grouped.
namespace beekapoo {
// Keep the packed layout, but let the irregular plaques overhang their
// allotted areas. Their sides overlap, with small unpainted gaps between
// independently warped corners rather than a rectangular panel backdrop.
struct PackedPanelBlock : phlooper::WarpedBlock {
  SectionSkin skin;
  bool paintedOutput = false;
  Vec outputStart;
  NVGcolor outputColor = nvgRGB(116, 116, 116);
  std::array<Vec, 4> cachedCorners{};
  uint64_t cachedSkin = ~uint64_t(0);
  unsigned cachedProfile = ~0u;
  std::vector<SectionGeometry> sectionGeometry;
  float cachedDepth = -1, cachedRounding = -1;
  Vec silhouetteOrigin, silhouetteScale;
  // Trace the very same extruded contours used by draw(), in panel space.
  void outlinePath(NVGcontext* vg) const {
    nvgBeginPath(vg);
    for (const auto& section : sectionGeometry) {
      bool first = true;
      for (auto point : section.silhouette) {
        Vec p = box.pos + silhouetteOrigin + point * silhouetteScale;
        if (first)
          nvgMoveTo(vg, p.x, p.y);
        else
          nvgLineTo(vg, p.x, p.y);
        first = false;
      }
      nvgClosePath(vg);
    }
  }
  void draw(const DrawArgs& args) override {
    if (box.size.x <= 0 || box.size.y <= 0) return;
    Vec first(-2.f, -2.f), last = box.size + Vec(2.f, 2.f);
    // Fit the complete perspective silhouette, including its back corners,
    // inside the module. Interior edges can still overlap adjacent blocks.
    if (parent) {
      first.x = std::max(first.x, .75f - box.pos.x);
      first.y = std::max(first.y, .75f - box.pos.y);
      last.x = std::min(last.x, parent->box.size.x - box.pos.x - .75f);
      last.y = std::min(last.y, parent->box.size.y - box.pos.y - .75f);
    }
    // Fit the actual silhouette rather than the artwork's nominal rectangle,
    // whose built-in margins otherwise leave an extra strip at the right.
    float d = clamp(depth, 0.f, std::min(box.size.x, box.size.y) * .25f);
    float amount = clamp(screwup, 0.f, std::min(box.size.x, box.size.y) * .12f);
    float margin = .5f + amount * .5f;
    auto jitter = [&](unsigned corner) {
      unsigned bits = shapeSeed * 0x9e3779b9u + corner * 0x85ebca6bu;
      bits ^= bits >> 16;
      bits *= 0x7feb352du;
      return (float(bits & 1023u) / 1023.f - .5f) * amount;
    };
    Vec face[] = {Vec(margin, margin), Vec(box.size.x - d - margin, margin),
                  Vec(box.size.x - d - margin, box.size.y - d * .65f - margin),
                  Vec(margin, box.size.y - d * .65f - margin)};
    Vec minimum(INFINITY, INFINITY), maximum(-INFINITY, -INFINITY);
    for (int i = 0; i < 4; ++i) {
      Vec front =
          face[i] + Vec(jitter(i * 2), jitter(i * 2 + 1)) + cornerOffsets[i];
      for (Vec point : {front, front + Vec(d, d * .65f)}) {
        minimum.x = std::min(minimum.x, point.x);
        minimum.y = std::min(minimum.y, point.y);
        maximum.x = std::max(maximum.x, point.x);
        maximum.y = std::max(maximum.y, point.y);
      }
    }
    nvgSave(args.vg);
    silhouetteScale = (last - first) / (maximum - minimum);
    silhouetteOrigin = first - minimum * silhouetteScale;
    nvgTranslate(args.vg, first.x, first.y);
    nvgScale(args.vg, (last.x - first.x) / (maximum.x - minimum.x),
             (last.y - first.y) / (maximum.y - minimum.y));
    nvgTranslate(args.vg, -minimum.x, -minimum.y);
    std::array<Vec, 4> corners;
    bool changed = cachedSkin != skin.seed || cachedProfile != skin.profile ||
                   cachedDepth != d || cachedRounding != skin.rounding;
    for (int i = 0; i < 4; ++i) {
      corners[i] =
          face[i] + Vec(jitter(i * 2), jitter(i * 2 + 1)) + cornerOffsets[i];
      changed |= !corners[i].equals(cachedCorners[i]);
    }
    if (changed) {
      sectionGeometry.clear();
      for (const auto& contour : sectionPolygons(corners, skin))
        sectionGeometry.emplace_back(contour, Vec(d, d * .65f), skin.rounding);
      cachedDepth = d;
      cachedRounding = skin.rounding;
      cachedCorners = corners;
      cachedSkin = skin.seed;
      cachedProfile = skin.profile;
    }
    // The color cut uses the same seed as the solid, with small independent
    // slopes. Keep the deformation inside the jack/caption padding.
    SectionGeometry::Paint paint;
    paint.fullWidth = outputStart.x <= 0;
    paint.origin =
        minimum + (outputStart - first) * (maximum - minimum) / (last - first);
    auto slant = [&](unsigned shift) {
      unsigned bits = unsigned(skin.seed >> shift);
      float magnitude = .9f + float((bits >> 1) & 31u) / 31.f * 1.8f;
      return bits & 1u ? magnitude : -magnitude;
    };
    paint.slope = Vec(slant(7) / std::max(10.f, maximum.y - paint.origin.y),
                      slant(19) / std::max(10.f, maximum.x - paint.origin.x));
    for (const auto& section : sectionGeometry)
      section.draw(args.vg, faceColor, paintedOutput ? &paint : nullptr,
                   outputColor);
    nvgRestore(args.vg);
  }
};
struct SubpatchNativeRack;
void installRackHooks();
void disconnectBeekapooSelection();
void duplicateBeekapooSelection(bool cables);
void copyBeekapooSelection();
history::ModuleChange* incomingGroupPreset(int64_t owner, json_t* root);
void queueSubpatchDeletion(int64_t owner, const std::vector<int64_t>& members);
// Temporarily lend the existing Rack's public containers to the subpatch UI.
// No RackWidget construction or private SDK entry points are required.
struct ScopedSubviewRack {
  SubpatchNativeRack* previous;
  explicit ScopedSubviewRack(SubpatchNativeRack* rack);
  explicit ScopedSubviewRack(app::RackWidget* rack);
  ~ScopedSubviewRack();
};
struct Module : engine::Module {
  std::atomic<float> panelWidth{8 * RACK_GRID_WIDTH};
  std::atomic<int> panelTheme{0};
  std::atomic<bool> showEditPanel{true};
  std::atomic<bool> hideControls{false};
  std::atomic<bool> lockExposure{false};
  std::mutex stateMutex;
  std::string patchName;
  std::string generationSet;
  std::string getGenerationSet() {
    std::lock_guard<std::mutex> lock(stateMutex);
    return generationSet;
  }
  void setGenerationSet(const std::string& id) {
    std::lock_guard<std::mutex> lock(stateMutex);
    generationSet = id;
  }
  bool customPatchName = false;
  bool freshDefault = true;
  std::string getPatchName() {
    std::lock_guard<std::mutex> lock(stateMutex);
    return patchName;
  }
  bool hasCustomPatchName() {
    std::lock_guard<std::mutex> lock(stateMutex);
    return customPatchName;
  }
  std::string displayPatchName(uint64_t hash) {
    std::lock_guard<std::mutex> lock(stateMutex);
    return customPatchName ? patchName : titleCase(patchName, hash);
  }
  void setPatchName(const std::string& name, bool custom = false) {
    std::lock_guard<std::mutex> lock(stateMutex);
    if (customPatchName && !custom) return;
    patchName = name;
    customPatchName = custom;
  }
  void restorePatchName(const std::string& name, bool custom) {
    std::lock_guard<std::mutex> lock(stateMutex);
    patchName = name;
    customPatchName = custom;
  }
  json_t* group = nullptr;
  // Incoming portable state lives only until the pending restore consumes it.
  json_t* pendingContents = nullptr;
  int portableSerializationDepth = 0;
  bool restoreAsPreset = false;
  std::function<json_t*(bool)> captureContents;
  bool copyBoundary = false;
  json_t* copyContents = nullptr;  // borrowed only during a native copy command
  bool restorePending = false;
  static constexpr int routeCapacity = 512;
  enum {
    WIGGLE_AMOUNT,
    SHOW_CABLE_OPACITY,
    // Keep published control IDs stable; unused slots are not controls.
    RANDOM_RANGE = 514,
    RANDOM_PROBABILITY,
    WIGGLE_PROBABILITY,
    PARAM_COUNT,
    WIGGLE_RANGE = WIGGLE_AMOUNT
  };
  // Already saved by users: never insert actions before these route IDs.
  static constexpr int inputBase = 6;
  static constexpr int ACTIONS_INPUT =
      520;  // Published port ID; do not renumber.
  static constexpr int CLOCK_CHANNEL = 0;
  static constexpr int SCAN_CHANNEL = 1;
  static constexpr int RESET_CHANNEL = 2;
  static constexpr int FIRST_ACTION_CHANNEL = 3;
  static constexpr int NEW_PATCH_CHANNEL = 7;
  static constexpr int GROW_CHANNEL = 8;
  static constexpr int FIRST_SETTING_CHANNEL = 9;
  static constexpr int SAVE_NEW_STEP_CHANNEL = 13;
  static constexpr int SAVE_STEP_CHANNEL = 14;
  static constexpr int RECALL_STEP_CHANNEL = 15;
  static constexpr int ACTION_CHANNEL_COUNT = 16;
  enum PendingAction : unsigned {
    RegenerateAction = 1u << 6,
    GrowAction = 1u << 7,
    SaveNewStepAction = 1u << 8,
    SaveStepAction = 1u << 9,
    RecallStepAction = 1u << 10
  };
  // Action ordinal, shared by panel ordering and channels 4 through 8.
  static int polyAction(int channel) {
    const int actions[] = {0, 3, 1, 4, 6};
    return actions[channel];
  }
  static int settingParam(int index) {
    const int params[] = {WIGGLE_RANGE, WIGGLE_PROBABILITY, RANDOM_RANGE,
                          RANDOM_PROBABILITY};
    return params[index];
  }
  std::atomic<float> settingCv[4]{};
  float actionSetting(int param) {
    float value = params[param].getValue();
    for (int i = 0; i < 4; ++i) {
      if (settingParam(i) != param) continue;
      value += settingCv[i].load(std::memory_order_relaxed);
      break;
    }
    return clamp(value, 0.f, 1.f);
  }
  std::atomic<uint64_t> activeInputs[routeCapacity / 64]{};
  std::atomic<uint64_t> silentInputs[routeCapacity / 64]{};
  void setInputSilence(int route, bool silent) {
    uint64_t bit = uint64_t(1) << (route % 64);
    if (silent)
      silentInputs[route / 64].fetch_or(bit, std::memory_order_release);
    else
      silentInputs[route / 64].fetch_and(~bit, std::memory_order_release);
  }
  void enableInput(int route, bool enabled) {
    uint64_t bit = uint64_t(1) << (route % 64);
    if (enabled)
      activeInputs[route / 64].fetch_or(bit, std::memory_order_release);
    else
      activeInputs[route / 64].fetch_and(~bit, std::memory_order_release);
  }
  struct QuietTimeTrigger {
    dsp::SchmittTrigger trigger;
    double sinceEdge = 1.;
    bool process(float voltage, float sampleTime) {
      if (sinceEdge < 1.) sinceEdge += sampleTime;
      if (!trigger.process(voltage)) return false;
      // Half a sample of tolerance accounts for sampleTime rounding.
      bool ready = sinceEdge >= 1. - .5 * sampleTime;
      sinceEdge = 0.;
      return ready;
    }
  };
  dsp::SchmittTrigger
      polyActionTriggers[NEW_PATCH_CHANNEL - FIRST_ACTION_CHANNEL + 1];
  dsp::SchmittTrigger saveStepTrigger, recallStepTrigger;
  QuietTimeTrigger growTrigger, saveNewStepTrigger;
  std::atomic<unsigned> pendingActions{0};
  std::atomic<unsigned> pendingHistory{0};
  std::atomic<int> pendingBypass{-1};
  std::shared_ptr<const SequenceBank> sequenceBank =
      std::make_shared<const SequenceBank>();
  std::atomic<int> sequenceCount{0}, playingStep{-1}, requestedStep{-1};
  std::atomic<bool> restoringSequence{false}, resetSequenceTransport{false};
  std::atomic<bool> clockedScan{false}, scanEnabled{false}, clockEnabled{true};
  std::atomic<unsigned> manualClocks{0}, manualResets{0};
  dsp::SchmittTrigger sequenceClock, sequenceReset;
  int lastScanStep = -2;
  void publishSequence(const SequenceBank& bank) {
    auto current = std::atomic_load(&sequenceBank);
    if (*current == bank) return;
    std::atomic_store(&sequenceBank,
                      std::make_shared<const SequenceBank>(bank));
    sequenceCount.store(int(bank.steps.size()), std::memory_order_release);
  }
  std::atomic<uint64_t> sequenceRecallEpoch{0};
  void recallStep(int step) {
    auto bank = std::atomic_load(&sequenceBank);
    if (step < 0 || step >= int(bank->steps.size())) return;
    sequenceRecallEpoch.fetch_add(1);
    // process() runs under Rack's engine lock. Resolve IDs at recall time,
    // never retain child pointers across deletion, undo or a patch load.
    for (const auto& entry : bank->steps[step]) {
      auto* child = APP->engine->getModule_NoLock(entry.module);
      if (!child || entry.param < 0 || entry.param >= int(child->params.size()))
        continue;
      auto* q = child->getParamQuantity(entry.param);
      float value = entry.getValue();
      if (!q || !q->isBounded() || !std::isfinite(value)) continue;
      if (!bank->locked(entry.module, entry.param) &&
          !APP->engine->getParamHandle_NoLock(entry.module, entry.param))
        APP->engine->setParamValue(
            child, entry.param,
            clamp(value, q->getMinValue(), q->getMaxValue()));
    }
    playingStep.store(step, std::memory_order_release);
    sequenceRecallEpoch.fetch_add(1);
  }
  void processSequence() {
    auto& actions = inputs[ACTIONS_INPUT];
    auto voltage = [&](int channel) {
      return channel < actions.getChannels() ? actions.getVoltage(channel)
                                             : 0.f;
    };
    bool clockEdge = sequenceClock.process(voltage(CLOCK_CHANNEL));
    bool enabled = clockEnabled.load(std::memory_order_relaxed);
    bool clock = enabled && clockEdge;
    bool reset = sequenceReset.process(voltage(RESET_CHANNEL));
    unsigned clocks = manualClocks.exchange(0, std::memory_order_acq_rel);
    unsigned resets = manualResets.exchange(0, std::memory_order_acq_rel);
    int request = requestedStep.exchange(-1);
    int count = sequenceCount.load(std::memory_order_acquire);
    bool scanning = enabled && scanEnabled.load(std::memory_order_relaxed);
    if (!count) {
      playingStep.store(-1);
      return;
    }
    // One step is a live patch, not a sequence. Only an explicit request
    // from deleting the playing step may restore the remaining snapshot.
    if (count == 1 && request < 0) {
      playingStep.store(0);
      lastScanStep = -2;
      return;
    }
    int scan = scanStep(voltage(SCAN_CHANNEL), count);
    bool scanned = scanning && actions.getChannels() > SCAN_CHANNEL;
    if (!scanning) {
      lastScanStep = -2;
    }
    // A poly lane cannot report its upstream cable connection. This explicit
    // choice also handles slow or stopped clocks without timeout guessing.
    bool clocked = clockedScan.load(std::memory_order_relaxed);
    if (reset || resets) {
      recallStep(0);
      lastScanStep = scan;
    } else if (request >= 0 && request < count) {
      recallStep(request);
      lastScanStep = scan;
    } else if (clock || clocks) {
      int next =
          scanned
              ? scan
              : (std::max(-1, playingStep.load()) + int(clocks) + int(clock)) %
                    count;
      recallStep(next);
      lastScanStep = scan;
    } else if (!clocked && (scanned && scan != lastScanStep)) {
      recallStep(scan);
      lastScanStep = scan;
    }
    if (!scanned) lastScanStep = -2;
  }
  Module() {
    generationSet = moduleSets().defaultId;
    config(PARAM_COUNT, ACTIONS_INPUT + 1, routeCapacity, 0);
    for (int i = SHOW_CABLE_OPACITY + 1; i < RANDOM_RANGE; ++i) {
      configParam(i, -INFINITY, INFINITY, 0.f, "Unused");
      getParamQuantity(i)->randomizeEnabled = false;
      getParamQuantity(i)->resetEnabled = false;
    }
    for (int i = 0; i < routeCapacity; ++i) {
      configInput(inputBase + i, "Exposed input");
      configOutput(i, "Exposed input connection");
      configBypass(inputBase + i, i);
    }
    configParam(WIGGLE_AMOUNT, 0.f, 1.f, .25f, "Wiggle range", "%", 0.f, 100.f);
    getParamQuantity(WIGGLE_AMOUNT)->randomizeEnabled = false;
    configParam(RANDOM_RANGE, 0.f, 1.f, 1.f, "Randomize range", "%", 0.f,
                100.f);
    configParam(RANDOM_PROBABILITY, 0.f, 1.f, .5f, "Randomize probability", "%",
                0.f, 100.f);
    configParam(WIGGLE_PROBABILITY, 0.f, 1.f, .5f, "Wiggle probability", "%",
                0.f, 100.f);
    getParamQuantity(WIGGLE_PROBABILITY)->randomizeEnabled = false;
    getParamQuantity(RANDOM_RANGE)->randomizeEnabled = false;
    getParamQuantity(RANDOM_PROBABILITY)->randomizeEnabled = false;
    for (int i = 0; i < 4; ++i)
      getParamQuantity(settingParam(i))->description =
          "Actions CV ch " + std::to_string(FIRST_SETTING_CHANNEL + i + 1);
    configParam(SHOW_CABLE_OPACITY, 0.f, 1.f, 1.f, "Cable opacity", "%", 0.f,
                100.f);
    getParamQuantity(SHOW_CABLE_OPACITY)->randomizeEnabled = false;
    getParamQuantity(SHOW_CABLE_OPACITY)->resetEnabled = false;
    configInput(ACTIONS_INPUT, "Actions");
  }
  void processInputRoutes() {
    for (int block = 0; block < routeCapacity / 64; ++block) {
      uint64_t bits = activeInputs[block].load(std::memory_order_acquire);
      uint64_t silent = silentInputs[block].load(std::memory_order_acquire);
      while (bits) {
        int bit = __builtin_ctzll(bits), route = block * 64 + bit;
        bits &= bits - 1;
        auto& input = inputs[inputBase + route];
        auto& output = outputs[route];
        int channels = input.getChannels();
        if (!channels) {
          // Rack's public setChannels(0) forces one channel. Native cable
          // propagation accepts zero, which preserves a child's unpatched
          // input normalization (including its default VCA gain).
          output.channels = (silent & (uint64_t(1) << bit)) ? 1 : 0;
          for (int c = 0; c < 16; ++c) output.setVoltage(0, c);
          continue;
        }
        // setChannels() ignores a port whose previous channel count is zero.
        // This active route has a real bridge cable, so reconnect it first.
        if (!output.channels) output.channels = 1;
        output.setChannels(channels);
        for (int c = 0; c < channels; c += 4)
          output.setVoltageSimd(input.getVoltageSimd<simd::float_4>(c), c);
      }
    }
  }
  void processBypass(const ProcessArgs&) override { processInputRoutes(); }
  void process(const ProcessArgs& args) override {
    processInputRoutes();
    auto& actions = inputs[ACTIONS_INPUT];
    auto voltage = [&](int channel) {
      return channel < actions.getChannels() ? actions.getVoltage(channel)
                                             : 0.f;
    };
    for (int i = 0; i < 4; ++i) {
      int channel = FIRST_SETTING_CHANNEL + i;
      settingCv[i].store(voltage(channel) / 10.f, std::memory_order_relaxed);
    }
    // Rebuilding the panel publishes intermediate banks. They must never
    // advance playback or queue random actions while the saved group loads.
    if (restoringSequence.load(std::memory_order_acquire)) return;
    if (resetSequenceTransport.exchange(false)) {
      sequenceClock.reset();
      sequenceReset.reset();
      for (auto& trigger : polyActionTriggers) trigger.reset();
      saveStepTrigger.reset();
      recallStepTrigger.reset();
      growTrigger = {};
      saveNewStepTrigger = {};
      lastScanStep = -2;
    }
    processSequence();
    unsigned triggered = 0;
    for (int channel = FIRST_ACTION_CHANNEL; channel <= NEW_PATCH_CHANNEL;
         ++channel) {
      int i = channel - FIRST_ACTION_CHANNEL;
      if (polyActionTriggers[i].process(voltage(channel)))
        triggered |= 1u << polyAction(i);
    }
    if (growTrigger.process(voltage(GROW_CHANNEL), args.sampleTime))
      triggered |= GrowAction;
    if (saveNewStepTrigger.process(voltage(SAVE_NEW_STEP_CHANNEL),
                                   args.sampleTime))
      triggered |= SaveNewStepAction;
    if (saveStepTrigger.process(voltage(SAVE_STEP_CHANNEL)))
      triggered |= SaveStepAction;
    if (recallStepTrigger.process(voltage(RECALL_STEP_CHANNEL)))
      triggered |= RecallStepAction;
    if (triggered)
      pendingActions.fetch_or(triggered, std::memory_order_relaxed);
  }
  // Rack invokes these while holding its engine lock. Apply child changes
  // from the UI step, after that lock is released, using native bypassModule.
  void onBypass(const BypassEvent&) override {
    pendingBypass.store(1, std::memory_order_release);
  }
  void onUnBypass(const UnBypassEvent&) override {
    pendingBypass.store(0, std::memory_order_release);
  }
  void onRandomize(const RandomizeEvent&) override {
    pendingHistory.fetch_or(1u << 1, std::memory_order_relaxed);
    pendingActions.fetch_or(1u << 1, std::memory_order_relaxed);
  }

  ~Module() override {
    json_decref(group);
    json_decref(pendingContents);
  }
  void saveGroup(json_t* next) {
    std::lock_guard<std::mutex> lock(stateMutex);
    json_decref(group);
    group = next;
    if (!group) {
      json_decref(pendingContents);
      pendingContents = nullptr;
    }
  }
  json_t* dataToJson() override {
    std::lock_guard<std::mutex> lock(stateMutex);
    auto* root = json_object();
    json_object_set_new(root, "panelWidth", json_real(panelWidth.load()));
    json_object_set_new(root, "panelTheme", json_integer(panelTheme.load()));
    json_object_set_new(root, "showEditPanel",
                        json_boolean(showEditPanel.load()));
    json_object_set_new(root, "hideControls",
                        json_boolean(hideControls.load()));
    json_object_set_new(root, "lockExposure",
                        json_boolean(lockExposure.load()));
    json_object_set_new(root, "name", json_string(patchName.c_str()));
    json_object_set_new(root, "customName", json_boolean(customPatchName));
    json_object_set_new(root, "generationSet",
                        json_string(generationSet.c_str()));
    if (group) {
      auto* snapshot = json_deep_copy(group);
      if (auto* sequence = restorePending
                               ? nullptr
                               : json_object_get(snapshot, "sequence")) {
        auto bank = std::atomic_load(&sequenceBank);
        saveSequenceSteps(sequence, bank->steps);
        json_object_set_new(sequence, "playing",
                            json_integer(playingStep.load()));
      }
      json_object_set_new(root, "group", snapshot);
    }
    // Ordinary Rack saves and history snapshots contain references only.
    // Clipboard/preset/duplicate commands opt into a self-contained package.
    // A native selection paste can serialize before its first widget step.
    // Until that import creates its children, the incoming package is the only
    // copy of their state. Preserve it across recovery, then consume it once.
    bool incoming = restorePending && pendingContents &&
                    (restoreAsPreset ||
                     json_integer_value(json_object_get(group, "owner")) != id);
    if (incoming || portableSerializationDepth > 0 || copyContents) {
      auto* fresh = restorePending && pendingContents
                        ? json_incref(pendingContents)
                    : copyContents    ? json_incref(copyContents)
                    : captureContents ? captureContents(copyBoundary)
                                      : nullptr;
      if (fresh) json_object_set_new(root, "contents", fresh);
    }
    return root;
  }
  void dataFromJson(json_t* root) override {
    std::lock_guard<std::mutex> lock(stateMutex);
    freshDefault = false;
    restoreAsPreset = portableSerializationDepth > 0;
    auto* panel = json_object_get(root, "showEditPanel");
    showEditPanel.store(!json_is_false(panel));
    hideControls.store(json_is_true(json_object_get(root, "hideControls")));
    lockExposure.store(json_is_true(json_object_get(root, "lockExposure")));
    restoringSequence.store(true, std::memory_order_release);
    requestedStep.store(-1);
    manualClocks.store(0);
    manualResets.store(0);
    pendingActions.store(0);
    pendingHistory.store(0);
    publishSequence(SequenceBank());
    auto* set = json_string_value(json_object_get(root, "generationSet"));
    generationSet = set && *set ? set : "fundamental";
    auto* theme = json_object_get(root, "panelTheme");
    panelTheme.store(json_is_integer(theme)
                         ? validPanelTheme(json_integer_value(theme))
                         : 0);
    auto* name = json_string_value(json_object_get(root, "name"));
    patchName = name ? name : "";
    customPatchName = json_is_true(json_object_get(root, "customName"));
    json_decref(group);
    auto* width = json_object_get(root, "panelWidth");
    float value =
        json_is_number(width) ? float(json_number_value(width)) : 180.f;
    panelWidth.store(std::isfinite(value) ? clamp(value, 45.f, 30000.f)
                                          : 180.f);
    group = json_deep_copy(json_object_get(root, "group"));
    json_decref(pendingContents);
    pendingContents = json_deep_copy(json_object_get(root, "contents"));
    restorePending = true;
  }
  json_t* takeRestore() {
    std::lock_guard<std::mutex> lock(stateMutex);
    if (!restorePending) return nullptr;
    restorePending = false;
    auto* restored = group ? json_deep_copy(group) : json_object();
    if (pendingContents) {
      json_object_set_new(restored, "contents", pendingContents);
      pendingContents = nullptr;
    }
    return restored;
  }
};
// UI-command scope only; never inferred from timing, autosave, or onSave.
struct PortableStateScope {
  Module* module;
  explicit PortableStateScope(Module* m) : module(m) {
    ++module->portableSerializationDepth;
  }
  ~PortableStateScope() { --module->portableSerializationDepth; }
  PortableStateScope(const PortableStateScope&) = delete;
  PortableStateScope& operator=(const PortableStateScope&) = delete;
};
// Renaming should not serialize or rebuild the contained patch on undo.
struct RenameHistory : history::Action {
  int64_t owner;
  std::string before, after;
  bool wasCustom, isCustom;
  RenameHistory(Module* m, const std::string& next, bool custom = true)
      : owner(m->id),
        before(m->getPatchName()),
        after(next),
        wasCustom(m->hasCustomPatchName()),
        isCustom(custom) {
    name = "rename Beekapoo";
  }
  void apply(const std::string& text, bool custom) {
    if (auto* m = dynamic_cast<Module*>(APP->engine->getModule(owner)))
      m->restorePatchName(text, custom);
  }
  void undo() override { apply(before, wasCustom); }
  void redo() override { apply(after, isCustom); }
};
// Registered as the original engine module, with a small hidden footprint while
// collapsed. The real widget keeps its dimensions, ownership, and UI stepping.
// On expansion the holder remains as a transparent full-size parent. Keeping
// its identity also makes Rack's selection/delete snapshots safe to finish.
struct Holder : app::ModuleWidget {
  app::ModuleWidget* original;
  Vec hiddenPosition = Vec(-INFINITY, -INFINITY);
  int64_t expectedLeft = -1;
  int64_t expectedRight = -1;
  bool expanderNeighborsMatch() const {
    return module->leftExpander.moduleId == expectedLeft &&
           module->rightExpander.moduleId == expectedRight;
  }
  explicit Holder(app::ModuleWidget* w) : original(w) {
    module = w->module;
    model = w->model;
    box.size = w->box.size;
    w->box.pos = Vec();
    addChild(w);
  }
  void appendContextMenu(ui::Menu* menu) override {
    original->appendContextMenu(menu);
  }
  void onButton(const ButtonEvent& e) override {
    // Controls still receive their real widget events; module-level actions
    // must target the registered holder, not its nested original widget.
    if (!APP->scene->rack->isSelected(this)) {
      original->widget::Widget::onButton(e);
      if (e.isConsumed()) return;
    }
    bool visible = original->visible;
    original->visible = false;
    ModuleWidget::onButton(e);
    original->visible = visible;
  }
  void onHoverKey(const HoverKeyEvent& e) override {
    // Native delete may destroy this object or its nested widget.
    WeakPtr<app::ModuleWidget> live = original;
    if (!live) return;
    live->widget::Widget::onHoverKey(e);
    if (e.isConsumed()) return;
    auto* afterChildren = live.get();
    if (!afterChildren) return;
    bool wasVisible = afterChildren->visible;
    afterChildren->visible = false;
    ModuleWidget::onHoverKey(e);
    if (live) live->visible = wasVisible;
    if (!e.isConsumed() && live) live->onHoverKey(e);
  }
  ~Holder() override {
    // Native Rack removal sees this wrapper, whereas the touched control's
    // nearest ModuleWidget ancestor is the original nested widget. Compare
    // against live descendants without dereferencing Rack's non-owning pointer.
    // An unwrapped original is no longer a child and keeps its touch target.
    if (APP && APP->scene && APP->scene->rack) {
      auto* rack = APP->scene->rack;
      if (rack->touchedParam)
        for (auto* param : getParams())
          if (rack->touchedParam == param) {
            rack->touchedParam = nullptr;
            break;
          }
    }
    // Only the original widget owns the engine module.
    module = nullptr;
  }
};
struct Beekapoo;
struct MergeExposure {
  enum Mode { All, Empty, Random, Source };
  Mode mode;
  int64_t source;
  MergeExposure(Mode mode = All, int64_t source = -1)
      : mode(mode), source(source) {}
};
void chooseMergeExposure(Beekapoo* destination);
struct RackLayoutSnapshot {
  std::map<int64_t, Vec> positions;
  std::vector<int64_t> selected;
  void capture() {
    auto* rack = APP->scene->rack;
    for (auto* w : rack->getModules())
      if (w->visible) positions[w->module->id] = w->box.pos;
    for (auto* w : rack->getSelected()) selected.push_back(w->module->id);
  }
  void restore() const {
    auto* rack = APP->scene->rack;
    app::ModuleWidget* last = nullptr;
    for (const auto& p : positions)
      if (auto* w = rack->getModule(p.first))
        if (w->visible) {
          w->box.pos = p.second;
          last = w;
        }
    if (last) rack->requestModulePos(last, last->box.pos);
    rack->deselectAll();
    for (auto id : selected)
      if (auto* w = rack->getModule(id))
        if (w->visible) rack->select(w, true);
  }
};
// Suppress presentation repair while native Undo or a merge is restoring
// several owners. Intermediate bridge endpoints are not a finished graph.
inline unsigned& cableMutationDepth() {
  static unsigned depth = 0;
  return depth;
}
inline uint64_t& cableTopologyEpoch() {
  static uint64_t epoch = 0;
  return epoch;
}
// One allocation-free topology scan per rendered frame, shared by all Beeks.
// Native tests/commands without a render frame always inspect current cables.
inline uint64_t cableTopologyHash(app::RackWidget* rack) {
  struct Cache {
    WeakPtr<app::RackWidget> rack;
    double frame = NAN;
    size_t count = 0;
    uint64_t epoch = 0, hash = 0;
  };
  static Cache cache;
  double frame = APP->window ? APP->window->getFrameTime() : NAN;
  auto* container = rack->getCableContainer();
  size_t count = container->children.size();
  if (std::isfinite(frame) && frame > 0 && cache.rack == rack &&
      cache.frame == frame && cache.count == count &&
      cache.epoch == cableTopologyEpoch())
    return cache.hash;
  uint64_t hash = 14695981039346656037ull;
  auto add = [&](uint64_t value) { hash = (hash ^ value) * 1099511628211ull; };
  for (auto* child : container->children) {
    auto* cw = dynamic_cast<app::CableWidget*>(child);
    if (!cw || !cw->cable) continue;
    auto* c = cw->cable;
    add(c->id);
    add(reinterpret_cast<uintptr_t>(c->inputModule));
    add(c->inputId);
    add(reinterpret_cast<uintptr_t>(c->outputModule));
    add(c->outputId);
    add(reinterpret_cast<uintptr_t>(cw->inputPort));
    add(reinterpret_cast<uintptr_t>(cw->outputPort));
    add(cw->visible);
  }
  cache.rack = rack;
  cache.frame = frame;
  cache.count = count;
  cache.epoch = cableTopologyEpoch();
  cache.hash = hash;
  return hash;
}
struct CableMutation {
  bool active = true;
  CableMutation() {
    ++cableMutationDepth();
    ++cableTopologyEpoch();
  }
  void finish() {
    if (active) {
      active = false;
      --cableMutationDepth();
      ++cableTopologyEpoch();
    }
  }
  ~CableMutation() { finish(); }
};
void reconcileBeekCables();
struct GroupHistory : computerscare::ModuleChange {
  RackLayoutSnapshot before, after;
  int64_t revealOnRedo = -1;
  void apply(bool forward);
  void undo() override { apply(false); }
  void redo() override { apply(true); }
};
// Cable/module actions can run after the group's state during Undo. Reset
// the naming baseline only once the whole topology transaction is finished.
struct TopologyHistory : history::ComplexAction {
  int64_t owner;
  explicit TopologyHistory(int64_t id) : owner(id) {}
  void resetName();
  void undo() override {
    {
      CableMutation mutation;
      history::ComplexAction::undo();
    }
    reconcileBeekCables();
    resetName();
  }
  void redo() override {
    {
      CableMutation mutation;
      history::ComplexAction::redo();
    }
    reconcileBeekCables();
    resetName();
  }
};
struct LetteredFace : phlooper::WarpedDropdown {
  computerscare::type::Text captionText;
  std::shared_ptr<window::Font> labelFont() override {
    return computerscare::type::font();
  }
  std::string displayLabel() override {
    return captionText.get(label(), shapeSeed);
  }
  bool fitLabel() const override { return true; }
};
struct ActionButton : LetteredFace {
  ActionButton() {
    textColor = nvgRGB(36, 36, 36);
    borderWidth = .5f;
  }
  int icon = -1;
  bool iconAndText = false;
  float iconTextInset = 17;
  float iconMagnification = 1.f;
  std::function<bool()> enabled;
  std::function<bool()> modified;
  std::function<std::string()> help;
  WeakPtr<ui::Tooltip> tooltip;
  void step() override {
    LetteredFace::step();
    if (tooltip) tooltip->text = help ? help() : label();
  }
  void onEnter(const EnterEvent&) override {
    if (!settings::tooltips || tooltip) return;
    auto* created = new computerscare::type::Tooltip;
    created->text = help ? help() : label();
    created->box.pos = getAbsoluteOffset(box.size);
    APP->scene->addChild(created);
    tooltip = created;
  }
  void onLeave(const LeaveEvent&) override { clearTooltip(); }
  void clearTooltip() {
    if (tooltip) {
      // Scene may already be traversing its children while this control is
      // destroyed. Leave sibling removal to that traversal.
      tooltip->hide();
      tooltip->requestDelete();
      tooltip = nullptr;
    }
  }
  ~ActionButton() override { clearTooltip(); }
  void draw(const DrawArgs& args) override {
    nvgSave(args.vg);
    DEFER({ nvgRestore(args.vg); });
    if (!isEnabled()) nvgGlobalAlpha(args.vg, .38f);
    showLabel = icon < 0 || iconAndText;
    if (iconAndText) textInset = iconTextInset;
    phlooper::WarpedDropdown::draw(args);
    if (icon < 0) return;
    drawing::drawActionIcon(
        args.vg, icon, box.size, isPressed(), iconAndText, shapeSeed,
        foregroundColor(), (icon == 15 || icon == 16) && modified && modified(),
        iconMagnification);
  }
  std::string text;
  std::function<std::string()> caption;
  std::function<void()> action;
  std::function<bool()> pressed;
  std::string label() override { return caption ? caption() : text; }
  bool isEnabled() const { return !enabled || enabled(); }
  bool isPressed() override { return pressed && pressed(); }
  void onButton(const ButtonEvent& e) override {
    if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
      if (!isEnabled()) {
        e.consume(nullptr);
        return;
      }
      WeakPtr<widget::Widget> live = this;
      auto callback = action;
      e.consume(this);
      if (callback) callback();
      if (!live) e.consume(nullptr);
      return;
    }
    widget::OpaqueWidget::onButton(e);
  }
};
struct ButtonMenu : ui::Menu {
  void step() override {
    ui::Menu::step();
    // Context menus start at Rack's rounded mouse position. Button anchors
    // and viewport fitting can leave a fractional position after Rack zoom.
    box.pos = box.pos.floor();
  }
  void draw(const DrawArgs& args) override {
    nvgSave(args.vg);
    nvgFontBlur(args.vg, 0);
    ui::Menu::draw(args);
    nvgRestore(args.vg);
  }
};
void styleControlButton(ActionButton* button, NVGcolor background, bool dark,
                        bool all = false) {
  button->faceColor = all ? (dark ? nvgRGB(26, 26, 26) : nvgRGB(92, 92, 92))
                          : (dark ? nvgRGB(70, 70, 70) : nvgRGB(214, 214, 214));
  button->textColor =
      (all != dark) ? nvgRGB(242, 242, 242) : nvgRGB(35, 35, 35);
  button->updateContrast(background, dark ? .57f : .8f);
  if (dark)
    for (auto& ink : button->textInks) ink = std::min(ink, .87f);
}
// Invisible hit target over the existing header artwork. Three cached SVG
// poses animate on the UI thread only while an outside selection can be added.
struct SelectionLogo : ActionButton {
  std::array<widget::SvgWidget, 2> jaws;
  bool hovered = false;
  bool cursorActive = false;
  float phase = 0;
  void releaseCursor() {
    if (cursorActive && APP && APP->window && APP->window->win)
      glfwSetCursor(APP->window->win, nullptr);
    cursorActive = false;
  }
  ~SelectionLogo() override { releaseCursor(); }
  void setDark(bool dark) {
    auto load = [dark](widget::SvgWidget& frame, const char* filename) {
      auto path = asset::plugin(pluginInstance, filename);
      frame.setSvg(dark ? darkHeaderSvg(path) : APP->window->loadSvg(path));
    };
    load(jaws[0], "res/Beekapoo/computerscare-chomp-1.svg");
    load(jaws[1], "res/Beekapoo/computerscare-chomp-2.svg");
  }
  void setAvailable(bool available) {
    if (visible == available) return;
    visible = available;
    hovered = false;
    releaseCursor();
    phase = 0;
    clearTooltip();
  }
  void advance(float seconds) {
    if (visible)
      phase = std::fmod(phase + seconds * (hovered ? 5.f : 1.8f), 1.f);
  }
  int pose() const {
    static constexpr int frames[] = {0, 1, 2, 1, 0, 0};
    return visible ? frames[std::min(5, int(phase * 6))] : 0;
  }
  void step() override {
    advance(float(APP->window->getLastFrameDuration()));
    ActionButton::step();
  }
  void onEnter(const EnterEvent& e) override {
    if (!visible) return;
    hovered = true;
    if (APP && APP->window && APP->window->win) {
      glfwSetCursor(APP->window->win, AddCursor::get());
      cursorActive = true;
    }
    ActionButton::onEnter(e);
  }
  void onLeave(const LeaveEvent& e) override {
    hovered = false;
    releaseCursor();
    ActionButton::onLeave(e);
  }
  void drawHover(NVGcontext* vg, Rect area, bool dark) const {
    if (!visible || !hovered) return;
    drawing::drawLogoHover(vg, area, dark);
  }
  void draw(const DrawArgs&) override {}  // The panel draws the logo last.
};
// Preserve native switch callbacks. Other parameter widgets can implement
// clicks or menus instead of switch gestures; cycle their quantity directly.
struct ExposedSwitch : app::Switch {
  FaceKind faceKind = Generated;
  int faceSize = 0;
  bool held = false;
  int faceNumber = -1;
  int faceModuleOrdinal = 0;
  bool multipleOptions() {
    auto* q = getParamQuantity();
    return !momentary && q && q->getRange() > 1.f;
  }
  ToggleWords words;
  std::function<std::string()> customCaption;
  ControlStyle skin = controlStyle("Parameter", "Module");
  WeakPtr<app::ParamWidget> source;
  struct Face : LetteredFace {
    ExposedSwitch* control;
    bool darkBackground = false;
    void setColors(const ControlStyle& skin, bool dark, NVGcolor background) {
      darkBackground = dark;
      faceColor = skin.color(0, dark);
      updateContrast(background);
    }
    std::string label() override {
      auto* q = control->getParamQuantity();
      if (!q) return "";
      if (control->faceNumber >= 0)
        return (control->faceModuleOrdinal > 0
                    ? std::to_string(control->faceModuleOrdinal) + "."
                    : "") +
               std::to_string(control->faceNumber);
      if (control->momentary)
        return control->customCaption ? control->customCaption()
                                      : q->getLabel();
      auto display = q->getDisplayValueString();
      bool binary = q->getMaxValue() - q->getMinValue() <= 1.f;
      // Standard SwitchQuantity returns an empty string for unnamed states.
      // Custom quantities own their display text, including numeric text.
      // A plain ParamQuantity only supplies default number formatting.
      if (!display.empty() &&
          (!binary || typeid(*q) != typeid(engine::ParamQuantity)))
        return display;
      if (binary)
        return q->getValue() > q->getMinValue() ? control->words.on
                                                : control->words.off;
      return std::to_string(int(std::round(q->getValue())));
    }
    NVGcontext* labelContext = nullptr;
    void draw(const DrawArgs& args) override {
      auto kind = control->faceKind;
      if (kind != Generated && !control->multipleOptions()) {
        auto* vg = args.vg;
        nvgSave(vg);
        nvgScale(vg, box.size.x / 24, box.size.y / 24);
        paintControlFace(vg, kind, 0, control->faceSize, darkBackground, true,
                         isPressed());
        if (control->faceNumber >= 0) {
          nvgFontFaceId(vg, computerscare::type::handle());
          nvgFontSize(vg, 7);
          nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
          nvgBeginPath(vg);
          nvgCircle(vg, 4, 4, 4);
          nvgFillColor(vg, nvgRGB(25, 25, 25));
          nvgFill(vg);
          nvgFillColor(vg, nvgRGB(255, 255, 255));
          nvgText(vg, 4, 4, label().c_str(), nullptr);
        }
        nvgRestore(vg);
        return;
      }
      labelContext = args.vg;
      LetteredFace::draw(args);
      labelContext = nullptr;
    }
    std::string fittedSource, fittedText;
    std::vector<std::string> fittedAlternatives;
    unsigned fittedSeed = 0;
    bool fittedBinary = false, fittedMomentary = false;
    float fittedWidth = -1, fittedHeight = -1, fittedScale = -1;
    std::string displayLabel() override {
      auto full = label();
      auto* q = control->getParamQuantity();
      bool binary = q && q->getMaxValue() - q->getMinValue() <= 1.f;
      if (full != fittedSource || shapeSeed != fittedSeed ||
          binary != fittedBinary || control->momentary != fittedMomentary ||
          fittedAlternatives.empty()) {
        fittedSource = full;
        fittedSeed = shapeSeed;
        fittedBinary = binary;
        fittedMomentary = control->momentary;
        fittedAlternatives.clear();
        auto alternatives = control->momentary
                                ? labelAlternatives(full)
                                : switchStateAlternatives(full, binary);
        for (const auto& candidate : alternatives)
          fittedAlternatives.push_back(
              computerscare::type::alternates(candidate, shapeSeed));
        fittedWidth = -1;
      }
      if (fittedAlternatives.size() <= 1) return LetteredFace::displayLabel();
      auto* vg = labelContext ? labelContext : APP->window->vg;
      bool pressed = isPressed();
      auto area = labelArea(geometry(pressed));
      // A momentary button should keep the same caption while held.
      if (control->momentary) {
        auto other = labelArea(geometry(!pressed));
        area.size.x = std::min(area.size.x, other.size.x);
        area.size.y = std::min(area.size.y, other.size.y);
      }
      float transform[6];
      nvgCurrentTransform(vg, transform);
      float scale =
          std::max(.1f, std::min(std::hypot(transform[0], transform[1]),
                                 std::hypot(transform[2], transform[3])));
      if (fittedWidth != area.size.x || fittedHeight != area.size.y ||
          fittedScale != scale) {
        fittedWidth = area.size.x;
        fittedHeight = area.size.y;
        fittedScale = scale;
        float minimum = std::min(control->momentary ? 7.f : 7.f / scale,
                                 area.size.y * .43f);
        nvgSave(vg);
        for (const auto& candidate : fittedAlternatives) {
          fittedText = candidate;
          if (fitText(vg, candidate, area).size >= minimum) break;
        }
        nvgRestore(vg);
      }
      return fittedText;
    }
    bool isPressed() override {
      if (control->multipleOptions()) return control->held;
      auto* q = control->getParamQuantity();
      return q && q->getValue() > q->getMinValue();
    }
    void onButton(const ButtonEvent&) override {}
    void onHover(const HoverEvent&) override {}
    void onEnter(const EnterEvent&) override {}
    void onLeave(const LeaveEvent&) override {}
  };
  ExposedSwitch() {
    box.size = Vec(25, 24);
    auto* face = new Face;
    face->control = this;
    face->configure(25, 24, 3, 2, .9f, 41);
    face->textSize = 11;
    face->textColor = nvgRGB(36, 36, 36);
    face->faceColor = nvgRGB(140, 140, 140);
    addChild(face);
  }
  void setIdentity(const std::string& label, const std::string& source,
                   const PatchIdentity& patch, bool dark, NVGcolor background) {
    faceNumber = -1;
    // Numbered siblings identify a channel family even if only one is exposed.
    // Use parameter names, never source artwork or internal parameter IDs.
    if (module && !multipleOptions() && paramNumberCount(label) == 1) {
      const auto family = paramNumberPattern(label);
      int number = paramNumber(label);
      for (auto* q : module->paramQuantities) {
        if (!q) continue;
        const auto sibling = q->getLabel();
        if (paramNumberPattern(sibling) == family &&
            paramNumberCount(sibling) == 1 && paramNumber(sibling) != number) {
          faceNumber = number;
          break;
        }
      }
    }
    skin = controlStyle(label, source, patch);
    words = toggleWords(patch);
    auto style = momentary ? momentaryButtonStyle(label, source, patch)
                           : buttonStyle(label, source, patch);
    for (auto* child : children)
      if (auto* face = dynamic_cast<Face*>(child)) {
        face->setColors(skin, dark, background);
        face->showLabel = true;
        face->shapeSeed = style.seed;
        face->screwup = .4f;
        face->upDepth = style.raised;
        face->downDepth = style.recessed;
        face->borderWidth = style.border;
        face->cornerOffsets = style.corners;
        face->box.size = style.size;
        if (faceKind != Generated && !multipleOptions())
          face->box.size = Vec(22, 22);

        face->box.pos = (Vec(25, 24) - face->box.size) * .5f;
        face->textSize = momentary ? 18 : 12;
      }
  }
  void onHover(const HoverEvent& e) override { e.consume(this); }
  void onDragStart(const DragStartEvent& e) override {
    if (e.button == GLFW_MOUSE_BUTTON_LEFT) held = true;
    if (auto* sw = dynamic_cast<app::Switch*>(source.get()))
      sw->onDragStart(e);
    else
      app::Switch::onDragStart(e);
  }
  void onDragEnd(const DragEndEvent& e) override {
    if (e.button == GLFW_MOUSE_BUTTON_LEFT) held = false;
    if (auto* sw = dynamic_cast<app::Switch*>(source.get()))
      sw->onDragEnd(e);
    else
      app::Switch::onDragEnd(e);
  }
  void onDoubleClick(const DoubleClickEvent& e) override {
    if (auto* sw = dynamic_cast<app::Switch*>(source.get()))
      sw->onDoubleClick(e);
    else
      app::Switch::onDoubleClick(e);
  }
};
struct MappingTooltip : computerscare::type::Tooltip {
  std::function<std::string()> caption;
  void step() override {
    text = caption ? caption() : "";
    computerscare::type::Tooltip::step();
  }
};
struct ParamVisual {
  virtual ~ParamVisual() = default;
  virtual void setVisualSize(float size) = 0;
};
template <class Base>
struct MappedParam : Base, ParamVisual {
  Vec naturalSize;
  WeakPtr<app::RackWidget> touchRack;
  float visualScale = 1;
  std::function<void(ui::Menu*)> extendMenu;
  void appendContextMenu(ui::Menu* menu) override {
    Base::appendContextMenu(menu);
    if (extendMenu) extendMenu(menu);
  }
  MappedParam() : naturalSize(this->box.size) {
    if (APP && APP->scene) touchRack = APP->scene->rack;
  }
  // This is another view of an existing parameter, not its defining widget.
  // Rack's Knob/Switch initializers change the source quantity's behavior.
  void initParamQuantity() override {}
  void setVisualSize(float size) override {
    visualScale = size / std::max(naturalSize.x, naturalSize.y);
    this->box.size = naturalSize * visualScale;
  }
  void draw(const typename Base::DrawArgs& args) override {
    Vec displayed = this->box.size;
    this->box.size = naturalSize;
    auto scaled = args;
    scaled.clipBox.pos = scaled.clipBox.pos / visualScale;
    scaled.clipBox.size = scaled.clipBox.size / visualScale;
    nvgSave(args.vg);
    nvgScale(args.vg, visualScale, visualScale);
    Base::draw(scaled);
    nvgRestore(args.vg);
    this->box.size = displayed;
  }
  void drawLayer(const typename Base::DrawArgs& args, int layer) override {
    Vec displayed = this->box.size;
    this->box.size = naturalSize;
    auto scaled = args;
    scaled.clipBox.pos = scaled.clipBox.pos / visualScale;
    scaled.clipBox.size = scaled.clipBox.size / visualScale;
    nvgSave(args.vg);
    nvgScale(args.vg, visualScale, visualScale);
    Base::drawLayer(scaled, layer);
    nvgRestore(args.vg);
    this->box.size = displayed;
  }
  std::function<std::string()> caption;
  WeakPtr<MappingTooltip> tip;
  void clearTip() {
    if (tip) {
      // Drop callbacks before the source control dies; Scene owns deletion.
      tip->caption = {};
      tip->hide();
      tip->requestDelete();
      tip = nullptr;
    }
  }
  ~MappedParam() override {
    // These controls can disappear while their Beek stays in Rack, so native
    // removeModule() cannot clear the last-touched parameter on their behalf.
    // Browser previews may outlive the rack during Scene teardown.
    if (auto* rack = touchRack.get())
      if (rack->touchedParam == this) rack->touchedParam = nullptr;
    clearTip();
  }
  void onEnter(const widget::Widget::EnterEvent&) override {
    if (!settings::tooltips || tip) return;
    auto* created = new MappingTooltip;
    created->caption = caption;
    created->box.pos = this->getAbsoluteOffset(this->box.size);
    APP->scene->addChild(created);
    tip = created;
  }
  void onLeave(const widget::Widget::LeaveEvent&) override { clearTip(); }
};
// Keep Rack responsible for port details and live voltages; only add the
// source module heading to the presentation on Beekapoo's front panel.
struct MappedPortTooltip : ui::Tooltip {
  WeakPtr<ui::Tooltip> native;
  WeakPtr<widget::Widget> anchor;
  std::function<std::string()> caption;
  void step() override {
    if (!native || !anchor) {
      hide();
      requestDelete();
      return;
    }
    native->step();
    std::string heading = caption ? caption() : "";
    heading = heading.substr(0, heading.find('\n'));
    text = heading.empty() ? native->text : heading + "\n" + native->text;
    ui::Tooltip::step();
    box.pos = anchor->getAbsoluteOffset(anchor->box.size).round();
    if (parent) box = box.nudge(parent->box.zeroPos());
  }
};
struct ScopedVisiblePortCables {
  widget::Widget* container = nullptr;
  std::list<widget::Widget*> hidden, hiddenCables;
  widget::Widget* cableContainer;
  ScopedVisiblePortCables(app::RackWidget* rack, app::PortWidget* source,
                          bool filterCables = false) {
    cableContainer = rack->getCableContainer();
    std::set<void*> omit;
    for (auto* cable : rack->getCompleteCablesOnPort(source))
      if (!cable->visible) {
        omit.insert(static_cast<void*>(cable->inputPlug));
        omit.insert(static_cast<void*>(cable->outputPlug));
      }
    if (filterCables)
      for (auto it = cableContainer->children.begin();
           it != cableContainer->children.end();) {
        auto current = it++;
        if (auto* cable = dynamic_cast<app::CableWidget*>(*current))
          if (!cable->visible &&
              (cable->inputPort == source || cable->outputPort == source))
            hiddenCables.splice(hiddenCables.end(), cableContainer->children,
                                current);
      }
    // PlugWidget is opaque in released Rack SDKs. Find its public parent
    // by identity, as the panel's plug-visibility code already does.
    for (auto* child : rack->children)
      for (auto* plug : child->children)
        if (omit.count(static_cast<void*>(plug))) container = child;
    if (!container) return;
    for (auto it = container->children.begin();
         it != container->children.end();) {
      auto current = it++;
      if (omit.count(static_cast<void*>(*current)))
        hidden.splice(hidden.end(), container->children, current);
    }
  }
  ~ScopedVisiblePortCables() {
    cableContainer->children.splice(cableContainer->children.begin(),
                                    hiddenCables);
    // Keep hidden plugs below visible ones; their ownership never changes.
    if (container)
      container->children.splice(container->children.begin(), hidden);
  }
};
struct VisiblePortDeleteItem : ui::MenuItem {
  WeakPtr<app::PortWidget> source;
  void onAction(const ActionEvent&) override {
    if (!source) return;
    ScopedVisiblePortCables scope(APP->scene->rack, source.get());
    source->deleteTopCableAction();
  }
};
// Private cached copies preserve the shared jack assets used by other modules.
inline std::shared_ptr<Svg> monochromeJack(const std::string& name) {
  static std::map<std::string, std::shared_ptr<Svg>> cache;
  auto& svg = cache[name];
  if (svg) return svg;
  auto bytes = system::readFile(
      asset::plugin(pluginInstance, "res/components/" + name + ".svg"));
  svg = std::make_shared<Svg>();
  svg->loadString(std::string(bytes.begin(), bytes.end()));
  auto gray = [](unsigned color) {
    unsigned level = unsigned(std::round((color & 255) * .2126 +
                                         ((color >> 8) & 255) * .7152 +
                                         ((color >> 16) & 255) * .0722));
    return (color & 0xff000000u) | level | (level << 8) | (level << 16);
  };
  auto paint = [&](NSVGpaint& p) {
    if (p.type == NSVG_PAINT_COLOR)
      p.color = gray(p.color);
    else if (p.type == NSVG_PAINT_LINEAR_GRADIENT ||
             p.type == NSVG_PAINT_RADIAL_GRADIENT)
      for (int i = 0; i < p.gradient->nstops; ++i)
        p.gradient->stops[i].color = gray(p.gradient->stops[i].color);
  };
  for (auto* shape = svg->handle->shapes; shape; shape = shape->next) {
    paint(shape->fill);
    paint(shape->stroke);
  }
  return svg;
}
struct PortFace : widget::OpaqueWidget {
  std::function<void(ui::Menu*)> extendMenu;
  bool compact = true, input = true;
  JackSmallPointingDown tinyDown;
  JackSmallPointingUp tinyUp;
  JackLargePointingDown largeDown;
  JackLargePointingUp largeUp;
  app::PortWidget* artwork() {
    auto* result = input ? static_cast<app::PortWidget*>(&largeDown)
                         : static_cast<app::PortWidget*>(&largeUp);
    result->type = input ? engine::Port::INPUT : engine::Port::OUTPUT;
    return result;
  }
  std::function<std::string()> caption;
  WeakPtr<ui::Tooltip> tip;
  bool nativeTooltip = false;
  void clearTip() {
    if (source) {
      LeaveEvent leave;
      source->onLeave(leave);
    }
    if (tip) {
      if (auto* fallback = dynamic_cast<MappingTooltip*>(tip.get()))
        fallback->caption = {};
      if (auto* mapped = dynamic_cast<MappedPortTooltip*>(tip.get()))
        mapped->caption = {};
      tip->hide();
      tip->requestDelete();
    }
    nativeTooltip = false;
    tip = nullptr;
  }
  void nativeTipAction(const std::function<void()>& action) {
    std::set<widget::Widget*> before(APP->scene->children.begin(),
                                     APP->scene->children.end());
    action();
    for (auto* child : APP->scene->children)
      if (!before.count(child))
        if (auto* tooltip = dynamic_cast<ui::Tooltip*>(child)) {
          auto* mapped = new MappedPortTooltip;
          mapped->native = tooltip;
          mapped->anchor = this;
          mapped->caption = caption;
          tooltip->hide();
          APP->scene->addChild(mapped);
          tip = mapped;
          nativeTooltip = true;
          break;
        }
  }
  void step() override {
    if (tip) {
      auto* hovered = APP->event->getHoveredWidget();
      auto* dragHovered = APP->event->getDragHoveredWidget();
      bool shown = visible;
      for (auto* p = parent; p && shown; p = p->parent) shown = p->visible;
      if (!shown || !settings::tooltips ||
          (hovered != this && hovered != source.get() && dragHovered != this &&
           dragHovered != source.get()))
        clearTip();
    }
    widget::OpaqueWidget::step();
  }
  ~PortFace() override { clearTip(); }
  WeakPtr<app::PortWidget> source;
  std::function<void(app::CableWidget*)> patched;
  PortFace() {
    tinyDown.setSvg(monochromeJack("jack-small-pointing-down"));
    tinyUp.setSvg(monochromeJack("jack-small-pointing-up"));
    largeDown.setSvg(monochromeJack("jack-large-pointing-down"));
    largeUp.setSvg(monochromeJack("jack-large-pointing-up"));
    tinyDown.type = engine::Port::INPUT;
    tinyUp.type = engine::Port::OUTPUT;
  }
  void onContextCreate(const ContextCreateEvent& e) override {
    tinyDown.onContextCreate(e);
    tinyUp.onContextCreate(e);
    largeDown.onContextCreate(e);
    largeUp.onContextCreate(e);
    widget::OpaqueWidget::onContextCreate(e);
  }
  void onContextDestroy(const ContextDestroyEvent& e) override {
    // These manually drawn members are not in the widget child tree. Release
    // every variant's cache before Rack destroys its graphics context, even
    // when a resize has switched to different jack artwork.
    tinyDown.onContextDestroy(e);
    tinyUp.onContextDestroy(e);
    largeDown.onContextDestroy(e);
    largeUp.onContextDestroy(e);
    widget::OpaqueWidget::onContextDestroy(e);
  }
  void draw(const DrawArgs& args) override {
    nvgSave(args.vg);
    if (compact) {
      tinyDown.type = engine::Port::INPUT;
      tinyUp.type = engine::Port::OUTPUT;
      if (input)
        tinyDown.draw(args);
      else
        tinyUp.draw(args);
    } else {
      Vec size = artwork()->box.size;
      nvgScale(args.vg, box.size.x / size.x, box.size.y / size.y);
      artwork()->draw(args);
    }
    nvgRestore(args.vg);
  }
  void drawLayer(const DrawArgs& args, int layer) override {
    if (!compact) {
      nvgSave(args.vg);
      Vec size = artwork()->box.size;
      nvgScale(args.vg, box.size.x / size.x, box.size.y / size.y);
      artwork()->drawLayer(args, layer);
      nvgRestore(args.vg);
    }
  }
  void onHover(const HoverEvent& e) override {
    // Rack highlights cables by exact port-widget identity. Target the real
    // endpoint, as we already do for patching, rather than the artwork face.
    if (source) {
      source->onHover(e);
      // Real mouse hover targets the original port for Rack's cable
      // highlighting, so its Enter event bypasses this front-panel face.
      // Create/decorate that same native tooltip before Rack dispatches Enter.
      if (auto* mapped = dynamic_cast<MappedPortTooltip*>(tip.get()))
        if (!mapped->native) clearTip();
      if (settings::tooltips && !tip && e.context &&
          e.context->target == source.get())
        nativeTipAction([&] {
          EnterEvent enter;
          source->onEnter(enter);
        });
    } else
      widget::OpaqueWidget::onHover(e);
  }
  void onButton(const ButtonEvent& e) override {
    if (!source) return;
    if (e.button == GLFW_MOUSE_BUTTON_RIGHT && e.action == GLFW_PRESS) {
      std::set<widget::Widget*> before(APP->scene->children.begin(),
                                       APP->scene->children.end());
      ScopedVisiblePortCables scope(APP->scene->rack, source.get(), true);
      source->onButton(e);
      for (auto* child : APP->scene->children)
        if (!before.count(child))
          for (auto* sub : child->children)
            if (auto* menu = dynamic_cast<ui::Menu*>(sub))
              if (menu->children.size() > 1 &&
                  dynamic_cast<ui::MenuLabel*>(menu->children.front()))
                if (auto* item = dynamic_cast<ui::MenuItem*>(
                        *std::next(menu->children.begin()))) {
                  // Native port menus start with the port name and Delete top
                  // cable.
                  auto* safe = new VisiblePortDeleteItem;
                  safe->source = source;
                  safe->text = item->text;
                  safe->rightText = item->rightText;
                  safe->disabled = item->disabled;
                  menu->addChildAbove(safe, item);
                  menu->removeChild(item);
                  delete item;
                }
      if (extendMenu)
        for (auto* child : APP->scene->children)
          if (!before.count(child))
            for (auto* sub : child->children)
              if (auto* menu = dynamic_cast<ui::Menu*>(sub)) extendMenu(menu);
      return;
    }
    if (e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS) {
      source->onButton(e);
      return;
    }
    // Rack's getTopPlug() includes invisible plugs. Temporarily omit hidden
    // internal plugs while it handles this click and starts the native drag,
    // so a front-panel gesture cannot pick up an invisible internal cable.
    ScopedVisiblePortCables hidden(APP->scene->rack, source.get());
    source->onButton(e);
    if (e.context && e.context->target == source.get())
      APP->event->setDraggedWidget(source.get(), e.button);
  }
  void onDragDrop(const DragDropEvent& e) override {
    std::vector<WeakPtr<app::CableWidget>> incomplete;
    for (auto* child : APP->scene->rack->getCableContainer()->children)
      if (auto* cable = dynamic_cast<app::CableWidget*>(child))
        if (!cable->isComplete()) incomplete.push_back(cable);
    if (source) nativeTipAction([&] { source->onDragDrop(e); });
    if (patched)
      for (auto& cable : incomplete)
        if (cable && cable->isComplete() && cable->cable) patched(cable.get());
  }
  void onDragEnter(const DragEnterEvent& e) override {
    if (source) nativeTipAction([&] { source->onDragEnter(e); });
  }
  void onDragLeave(const DragLeaveEvent& e) override {
    if (source) source->onDragLeave(e);
    clearTip();
  }
  void onEnter(const EnterEvent& e) override {
    if (auto* mapped = dynamic_cast<MappedPortTooltip*>(tip.get()))
      if (!mapped->native) clearTip();
    if (!settings::tooltips || tip) return;
    if (source && source->module) {
      nativeTipAction([&] { source->onEnter(e); });
    } else {
      auto* fallback = new MappingTooltip;
      fallback->caption = caption;
      fallback->box.pos = getAbsoluteOffset(box.size);
      APP->scene->addChild(fallback);
      tip = fallback;
    }
  }
  void onLeave(const LeaveEvent& e) override { clearTip(); }
};
struct ActionJack : JackSmallPointingDown {
  ActionJack() { setSvg(monochromeJack("jack-small-pointing-down")); }
};
#include "Beekapoo/panel/BeekapooActionsTooltip.hpp"
struct Beekapoo : app::ModuleWidget {
  struct Lettering : widget::Widget {
    Beekapoo* owner = nullptr;
    void draw(const DrawArgs& args) override { owner->drawPanelText(args); }
  };
  struct MappedControls : widget::Widget {
    Beekapoo* owner = nullptr;
    void draw(const DrawArgs& args) override {
      owner->paintMappingHighlights(args);
      widget::Widget::draw(args);
    }
  };
  struct Member {
    int64_t id;
    Vec position;
    WeakPtr<app::ModuleWidget> widget;
    WeakPtr<Holder> holder;
  };
  struct InputDestination {
    int64_t id;
    int port;
    int64_t bridge = -1;
    InputDestination(int64_t id, int port, int64_t bridge = -1)
        : id(id), port(port), bridge(bridge) {}
  };
  struct SharedInput {
    int64_t key = -1;
    std::string label;
    std::vector<InputDestination> extra;
    std::set<int64_t> incoming;
  };
  struct Port {
    int64_t id;
    int portId;
    bool input;
    Vec originalPosition;
    PortFace* face;
    int route = -1;
    int64_t bridge = -1;
    SharedInput shared;
    bool targets(int64_t moduleId, int inputId) const {
      if (id == moduleId && portId == inputId) return true;
      for (const auto& to : shared.extra)
        if (to.id == moduleId && to.port == inputId) return true;
      return false;
    }
    Port(int64_t id, int port, bool input, Vec pos, PortFace* face)
        : id(id),
          portId(port),
          input(input),
          originalPosition(pos),
          face(face) {}
  };
  void ensureInputEndpoints(int slot);
  void restoreSelectionCables(json_t* contents,
                              const std::map<int64_t, int64_t>& ids);
  void attachInput(Port& p, int preferred, int64_t bridge);
  void detachInput(Port& p);
  void pruneSharedInputs(const std::set<int64_t>& removed);
  bool releaseSharedInputs(const std::set<int64_t>& removed,
                           history::ComplexAction* batch);
  bool inputBridge(const engine::Cable* c) const;
  bool discardInvalidBridge(app::CableWidget* cable);
  void syncInputCables(bool editing);
  const Port* inputRoute(const engine::Cable* cable) const;
  bool panelEndpoint(int64_t id, int port, bool input) const;
  enum class CableRole { Unrelated, Bridge, Internal, Panel };
  CableRole cableRole(const engine::Cable* cable) const;
  bool reconcileCablePresentation();
  uint64_t presentationTopology = 0, inputTopology = 0;
  bool presentationReady = false, inputTopologyReady = false;
  void withInputCablePresentation(app::PortWidget* target,
                                  const std::function<void()>& action);
  void rewireInput(app::CableWidget* cw, app::PortWidget* target);
  app::RackWidget* homeRack = nullptr;
  std::vector<Member> members;
  std::map<int64_t, Vec> subpatchPositions;
  bool expanded = false;
  float browserParkingRow = NAN;
  bool ejecting = false;
  bool lastBypass = false;
  bool captureNewModules = true, hasEditPlacement = false;
  bool markMembers = true;
  std::set<std::pair<int64_t, int>> randomLocks;
  bool randomLocked(int64_t id, int param) const {
    return randomLocks.count({id, -1}) || randomLocks.count({id, param});
  }
  void toggleRandomLock(int64_t id, int param) {
    auto* action = beginAction("toggle Subpatch lock");
    auto key = std::make_pair(id, param);
    if (!randomLocks.erase(key)) randomLocks.insert(key);
    saveGroup();
    finishAction(action);
  }
  void unlockRandomization() {
    if (randomLocks.empty()) return;
    auto* action = beginAction("unlock Subpatch");
    randomLocks.clear();
    saveGroup();
    finishAction(action);
  }
  bool arrangeByModule = false, groupPortsByModule = false;
  bool jacksOnly = false;
  bool editShowsText = false;
  std::set<int64_t> panelCableIds, knownCableIds, internalCableIds;
  // Signal routing is independent of whether a cable is drawn on the panel.
  std::set<int64_t> routedCableIds;
  struct PlugWidgets {
    WeakPtr<widget::Widget> input, output;
  };
  std::map<int64_t, PlugWidgets> plugWidgets;
  float actionPulse[6]{};
  float returnHighlight = 0;
  bool mergeHighlighted = false;
  std::vector<Port> ports;
  widget::Widget* controls = nullptr;
  Lettering* lettering = nullptr;
  struct Parameter {
    int64_t id;
    int paramId;
    app::ParamWidget* knob;
  };
  std::vector<Parameter> parameters;
  PanelCustomization customization;
  Layouts layouts;
  PanelGeometry& geometry() { return layouts[panelArrangement()]; }
  // A member's saved ordinal survives Rack ID remapping on import.
  int memberOrdinal(int64_t id) const {
    for (size_t i = 0; i < members.size(); ++i)
      if (members[i].id == id) return int(i);
    return -1;
  }
  std::string sourceLabel(LabelKey key);
  std::string portCaption(PortFace* face, const std::string& fallback) const {
    for (const auto& p : ports)
      if (p.face == face)
        return controlLabel({p.id, p.input ? 1 : 2, p.portId}, fallback);
    return fallback;
  }
  std::string controlLabel(LabelKey key, const std::string& fallback) const {
    if (key.kind == customHeadingLabel) {
      for (auto& b : customization.custom.blocks)
        if (b.id == key.module) return b.name.empty() ? b.title : b.name;
      return fallback;
    }
    auto it = customization.labels.find(key);
    return it == customization.labels.end() ? fallback : it->second;
  }
  std::vector<LabelKey> labelTargets(LabelKey key, bool grouped);
  void setControlLabels(const std::vector<LabelKey>& keys,
                        const std::string& text);
  void clearCustomLabels() {
    std::vector<LabelKey> keys;
    for (auto& b : customization.custom.blocks)
      if (!b.name.empty()) keys.push_back({b.id, customHeadingLabel, 0});
    for (const auto& entry : customization.labels) keys.push_back(entry.first);
    if (!keys.empty()) setControlLabels(keys, "");
  }
  struct LabelSizeSlider : ui::Slider {
    struct Size : Quantity {
      WeakPtr<Beekapoo> owner;
      bool heading;
      float value;
      float getMinValue() override { return 8; }
      float getMaxValue() override { return 20; }
      float getDefaultValue() override { return heading ? 13 : 11; }
      std::string getLabel() override {
        return heading ? "Module label size" : "Param label size";
      }
      float getValue() override { return value; }
      std::string getDisplayValueString() override {
        return std::to_string(int(std::round(value)));
      }
      void setValue(float v) override {
        value = math::clamp(v, getMinValue(), getMaxValue());
        if (!owner) return;
        auto& c = owner->customization;
        int& target = heading ? c.moduleLabelSize : c.paramLabelSize;
        if (target == std::round(value)) return;
        target = int(std::round(value));
        for (auto& label : owner->controlLabels) {
          bool title = !label.targets.empty() &&
                       label.targets.front().kind >= moduleHeadingLabel;
          if (title != heading) continue;
          label.fontSize = target;
          label.prepared = label.readable = false;
        }
        owner->saveGroup();
      }
    } sizeValue;
    LabelSizeSlider(Beekapoo* owner, bool heading) {
      sizeValue.owner = owner;
      sizeValue.heading = heading;
      sizeValue.value = heading ? owner->customization.moduleLabelSize
                                : owner->customization.paramLabelSize;
      quantity = &sizeValue;
      box.size.x = 215;
    }
  };
#include "Beekapoo/panel/BeekapooStyleActions.hpp"
  void appendLabelsMenu(ui::Menu* menu) {
    appendLooksMenu(menu);
    WeakPtr<Beekapoo> live = this;
    menu->addChild(createSubmenuItem("Labels", "", [live](ui::Menu* sub) {
      if (!live) return;
      for (bool heading : {true, false})
        sub->addChild(new LabelSizeSlider(live.get(), heading));
      sub->addChild(new ui::MenuSeparator);
      sub->addChild(createSubmenuItem(
          "Repeated controls", captionName(live->customization.looks.grouping),
          [live](ui::Menu* m) {
            for (int i = 0; i <= Plain; i++)
              m->addChild(createCheckMenuItem(
                  captionName(i), "",
                  [live, i] {
                    return live && live->customization.looks.grouping == i;
                  },
                  [live, i] {
                    if (live)
                      live->changeLooks([&](PanelLooks& c) { c.grouping = i; });
                  }));
            m->addChild(createMenuItem("Clear group overrides", "", [live] {
              if (live)
                live->changeLooks([](PanelLooks& c) {
                  for (auto& o : c.overrides) o.second.grouping = -1;
                });
            }));
          }));
      sub->addChild(createMenuItem("Show hidden labels", "", [live] {
        if (live)
          live->changeLooks([](PanelLooks& c) {
            for (auto& o : c.overrides) o.second.hidden = false;
          });
      }));
      auto& c = live->customization;
      bool empty = c.labels.empty() &&
                   std::none_of(c.custom.blocks.begin(), c.custom.blocks.end(),
                                [](const CustomLayout::Block& b) {
                                  return !b.name.empty();
                                });
      sub->addChild(createMenuItem(
          "Reset custom labels", "",
          [live] {
            if (live) live->clearCustomLabels();
          },
          empty));
    }));
  }
  bool hasCustomPortLabel(PortFace* face) const {
    for (const auto& p : ports)
      if (p.face == face)
        return customization.labels.count({p.id, p.input ? 1 : 2, p.portId});
    return false;
  }
  bool mappingExposed(LabelKey key);
  bool canToggleMapping(LabelKey key);
  void toggleMapping(LabelKey key);
  void appendExposureItem(ui::Menu* menu, LabelKey key);
  bool mappingHovered(LabelKey key);
  bool mappingHovered(LabelKey key, bool frontView);
  bool mappingHoverEnabled(bool allowExpose = false);
  void paintMappingHighlights(const DrawArgs& args);
  void appendLabelMenu(ui::Menu* menu, LabelKey key, bool grouped = false);
  void appendModuleRename(ui::Menu* menu, int64_t id);
  void editControlLabel(LabelKey key, bool grouped);
  void editCaption(std::vector<LabelKey> keys);

#include "Beekapoo/editing/BeekapooFrontLocks.hpp"
#include "Beekapoo/editing/BeekapooKeyboard.hpp"
#include "Beekapoo/sequence/BeekapooSequenceUi.hpp"
  int layoutTier = 0;  // Derived responsive tier.
  float requestedWidth = 180, lastLayoutWidth = -1;
  bool resizingPanel = false;
  bool controlsHidden = false;
  ResponsiveLayout responsive;
  PatchIdentity appearance;
  int appliedTheme = -1;
  bool darkPanel() const { return appliedTheme == 1; }
  void applyTheme(bool force = false) {
    bool dark = resolveDarkTheme(
        module ? getModule<Module>()->panelTheme.load() : 0,
        preferences().defaultTheme, settings::preferDarkPanels);
    if (!force && appliedTheme == int(dark)) return;
    appliedTheme = int(dark);
    titleFrame->faceColor = dark ? nvgRGB(44, 44, 44) : nvgRGB(200, 200, 200);
    ownFrame->faceColor = dark ? nvgRGB(40, 40, 40) : nvgRGB(214, 214, 214);
    frame->faceColor = dark ? nvgRGB(46, 46, 46) : nvgRGB(204, 204, 204);
    for (auto* block : memberFrames) block->faceColor = frame->faceColor;
    inputFrame->faceColor = dark ? nvgRGB(55, 55, 55) : nvgRGB(204, 204, 204);
    outputFrame->faceColor = dark ? nvgRGB(25, 25, 25) : nvgRGB(116, 116, 116);
    for (auto* block : memberFrames)
      block->outputColor = outputFrame->faceColor;
    for (auto* block : memberInputFrames)
      block->faceColor = inputFrame->faceColor;
    for (auto* block : memberOutputFrames)
      block->faceColor = outputFrame->faceColor;
    for (auto* svg : {&titleArtwork, &logoArtwork}) {
      auto path = asset::plugin(pluginInstance,
                                svg == &titleArtwork
                                    ? "res/Beekapoo/title.svg"
                                    : "res/Beekapoo/computerscare-logo.svg");
      svg->setSvg(dark ? darkHeaderSvg(path) : APP->window->loadSvg(path));
    }
    auto buttonStyle = [dark](ActionButton* button, NVGcolor background,
                              bool all = false) {
      styleControlButton(button, background, dark, all);
    };
    for (auto* button : managementButtons)
      buttonStyle(button, titleFrame->faceColor);
    addSelectionButton->setDark(dark);
    for (auto* button : sequenceButtons)
      buttonStyle(button, ownFrame->faceColor);
    if (stepSelector) buttonStyle(stepSelector, titleFrame->faceColor);
    buttonStyle(regenerateButton, ownFrame->faceColor);
    buttonStyle(growPatchButton, ownFrame->faceColor);
    buttonStyle(growButton, titleFrame->faceColor);
    for (size_t i = 0; i < actionButtons.size(); ++i)
      buttonStyle(actionButtons[i], ownFrame->faceColor, i >= 3);
    std::array<phlooper::WarpedBlock*, 3> sections{
        {frame, inputFrame, outputFrame}};
    for (int i = 0; i < 3; ++i)
      for (auto* button : {sectionAddButtons[i], sectionRerollButtons[i],
                           sectionRemoveButtons[i]})
        buttonStyle(button, sections[i]->faceColor);
    for (auto* own :
         {getParam(Module::WIGGLE_AMOUNT), getParam(Module::RANDOM_RANGE),
          getParam(Module::RANDOM_PROBABILITY),
          getParam(Module::WIGGLE_PROBABILITY)})
      if (auto* knob = dynamic_cast<ThemedSmallKnob*>(own)) knob->setDark(dark);
    for (auto* item : controls->children) {
      if (auto* knob = dynamic_cast<ThemedSmallKnob*>(item))
        knob->setDark(dark);
      if (auto* knob = dynamic_cast<ParametricKnob*>(item)) knob->setDark(dark);
      if (auto* button = dynamic_cast<ExposedSwitch*>(item)) {
        for (auto* child : button->children)
          if (auto* face = dynamic_cast<ExposedSwitch::Face*>(child)) {
            face->setColors(button->skin, dark, frame->faceColor);
          }
      }
    }
    applyBlockColors();
  }
  void setAllThemes(int choice) {
    preferences().defaultTheme = validPanelTheme(choice);
    preferences().save();
    for (auto* w : homeRack->getModules())
      if (auto* owner = dynamic_cast<Beekapoo*>(w))
        if (auto* m = owner->getModule<Module>()) m->panelTheme.store(0);
  }
  void themeMenu(ui::Menu* menu) {
    menu->addChild(createSubmenuItem(
        "Theme", panelThemeName(getModule<Module>()->panelTheme.load()),
        [this](ui::Menu* sub) {
          sub->addChild(createMenuLabel("This module"));
          for (int choice = 0; choice < 3; ++choice)
            sub->addChild(createCheckMenuItem(
                panelThemeName(choice), "",
                [this, choice] {
                  return getModule<Module>()->panelTheme.load() == choice;
                },
                [this, choice] {
                  getModule<Module>()->panelTheme.store(choice);
                }));
          sub->addChild(new ui::MenuSeparator);
          sub->addChild(createMenuLabel("All Beekapoos"));
          for (int choice = 0; choice < 3; ++choice)
            sub->addChild(createCheckMenuItem(
                choice ? panelThemeName(choice) : "Default (Rack)", "",
                [choice] { return preferences().defaultTheme == choice; },
                [this, choice] { setAllThemes(choice); }));
        }));
  }
  uint64_t namedTopology = 0;
  GenerationRecord generation;
  bool namedTopologyReady = false;
  void refreshGeneratedName();
  void resetNameTopology() {
    namedTopologyReady = false;
    refreshGeneratedName();
  }
  uint64_t appearanceSnapshot = 0;
  unsigned appearancePoll = 0;
  bool refreshAppearance() {
    std::vector<std::string> types, snapshot;
    std::map<int64_t, int> index;
    for (const auto& member : members)
      if (auto* w = find(member.id)) {
        index[member.id] = int(types.size());
        types.push_back(moduleStyleName(w->model));
        snapshot.push_back(std::to_string(member.id) + types.back());
      }
    std::vector<StyleCable> cables;
    if (!index.empty())
      for (auto* wire : homeRack->getCompleteCables()) {
        auto* c = wire->cable;
        if (panelCableIds.count(c->id)) continue;
        auto a = index.find(c->outputModule->id),
             b = index.find(c->inputModule->id);
        if (a == index.end() || b == index.end()) continue;
        cables.emplace_back(
            a == index.end() ? -1 : a->second, c->outputId,
            b == index.end() ? -1 : b->second, c->inputId,
            a == index.end() ? moduleStyleName(c->outputModule->model) : "",
            b == index.end() ? moduleStyleName(c->inputModule->model) : "");
        snapshot.push_back(identityRecord(
            {std::to_string(c->outputModule->id), std::to_string(c->outputId),
             std::to_string(c->inputModule->id), std::to_string(c->inputId),
             cables.back().outsideFrom, cables.back().outsideTo}));
      }
    std::sort(snapshot.begin(), snapshot.end());
    uint64_t signature = identityHash(identityRecord(snapshot));
    if (signature == appearanceSnapshot) return false;
    appearanceSnapshot = signature;
    auto next = patchIdentity(types, cables);
    bool changed = next != appearance;
    appearance = next;
    return changed;
  }

  widget::SvgWidget titleArtwork, logoArtwork;
  Rect titleInk, headerArtworkArea, headerLogoArea;
  computerscare::type::Text titleText;
  ComputerscareResizeHandle *leftHandle = nullptr, *rightHandle = nullptr;
  phlooper::WarpedBlock *ownFrame = nullptr, *titleFrame = nullptr;
  struct ControlLabel {
    std::vector<LabelKey> targets;
    Rect bounds() const {
      float h = maxHeight > 0 ? maxHeight : 26.f;
      return Rect(pos - Vec(align == NVG_ALIGN_CENTER ? width * .5f : 0,
                            maxHeight > 0 ? 0 : h * .5f),
                  Vec(width, h));
    }
    // Keep text layout and tab order independent of pointer targets.
    mutable float renderedWidth = 0;
    int background = -1;
    int paramSlot = -1;
    Rect renameBounds() const {
      Rect r = bounds();
      // The layout reserves room for wrapping. Only the displayed lines
      // belong to the label, leaving the area beneath it draggable.
      if (readable && !lines.empty() && lineHeight > 0)
        r.size.y = std::min(r.size.y, lineHeight * float(lines.size()) + 1.f);
      if (renderedWidth > 0) {
        float w = std::min(r.size.x, renderedWidth);
        if (align == NVG_ALIGN_CENTER) r.pos.x += (r.size.x - w) * .5f;
        r.size.x = w;
      }
      return r;
    }
    Vec pos;
    float width;
    std::string text;
    std::string abbreviation;
    std::string sizingGroup;
    mutable std::string preparedText;
    bool output;
    bool required;
    bool preserveCase;
    int align;
    float fontSize, maxHeight;
    mutable bool prepared = false, readable = false;
    mutable float preparedSize = 0, lineHeight = 0;
    mutable std::vector<std::string> lines;
    ControlLabel(Vec position, float available, std::string label, bool out,
                 int alignment, float size = 0, float height = 0,
                 bool always = false, bool exactCase = false)
        : pos(position),
          width(available),
          text(std::move(label)),
          output(out),
          required(always),
          preserveCase(exactCase),
          align(alignment),
          fontSize(size),
          maxHeight(height) {}
    std::vector<std::string> alternatives() const {
      if (preserveCase) return {text};
      if (abbreviation.empty() || abbreviation == text)
        return labelAlternatives(text, required);
      // Module captions keep the complete name first, then their curated
      // short name, before trying more aggressive generic abbreviations.
      auto choices = labelAlternatives(abbreviation, required);
      choices.insert(choices.begin(), text);
      return choices;
    }
  };
  std::vector<ControlLabel> controlLabels;
  std::vector<ActionButton*> actionButtons;
  std::vector<ActionButton*> managementButtons;
  SelectionLogo* addSelectionButton = nullptr;
  double savedPresetUntil = 0, regeneratedUntil = 0;
  ActionButton* regenerateButton = nullptr;
  ActionButton* growPatchButton = nullptr;
  ActionButton* growButton = nullptr;
  std::array<ActionButton*, 3> sectionAddButtons{}, sectionRerollButtons{},
      sectionRemoveButtons{};
  int hoveredSection = -1;
  struct SectionCandidates {
    std::vector<app::ParamWidget*> parameters;
    std::vector<app::PortWidget*> inputs, outputs;
  };
  SectionCandidates sectionCandidates(bool allParameters = false,
                                      int64_t memberId = -1);
  bool sectionPortProtected(const Port& p);
  void appendClearExposureMenu(ui::Menu* menu);
  void clearExposure(int kind);
  bool clearExposureMappings(int kind, const std::set<int64_t>& keep = {});
  bool canClearExposure(const Port& port);
  bool addExposedControl(int kind, int64_t memberId = -1);
  bool rerollExposedControls(int kind, int64_t memberId = -1);
  bool removeExposedControl(int kind, int64_t memberId = -1);
  bool foldSelfPatchedInput(history::ComplexAction* parent = nullptr,
                            int64_t memberId = -1);
  bool changeExposedControls(int kind, bool reroll,
                             history::ComplexAction* parent = nullptr,
                             int64_t memberId = -1, int64_t blockId = -1);
  void sectionControlAction(int kind, int operation);
  void compactSubpatch();
  void updateSectionAddButtons(Vec mouse);
  phlooper::WarpedBlock* frame = nullptr;
  phlooper::WarpedBlock *inputFrame = nullptr, *outputFrame = nullptr;
  struct Heading {
    Vec pos;
    std::string text;
    bool output;
    mutable computerscare::type::Text rendered;
  };
  std::vector<Heading> headings;
  std::string memberName(int64_t id, bool panel = false) {
    static const ModuleNames names = [] {
      auto path =
          asset::plugin(pluginInstance, "res/Beekapoo/module-names.json");
      json_error_t error;
      auto* root = json_load_file(path.c_str(), JSON_REJECT_DUPLICATES, &error);
      if (!root) WARN("Beekapoo module names: %s", error.text);
      ModuleNames result(root);
      json_decref(root);
      return result;
    }();
    auto* w = find(id);
    if (!w || !w->model) return "Module";
    int count = 0, index = 0;
    for (const auto& m : members)
      if (auto* other = find(m.id))
        if (other->model == w->model) {
          ++count;
          if (m.id == id) index = count;
        }
    std::string name = w->model->name.empty() ? w->model->slug : w->model->name;
    if (panel && w->model->plugin)
      name = names.lookup(w->model->plugin->slug, w->model->slug, name);
    return name + (count > 1 ? " #" + std::to_string(index) : "");
  }
  WeakPtr<widget::Widget> subview;
  void showView();
  WeakPtr<widget::Widget> editSession;
  bool editPreview = false;
  json_t* portableContents(bool external);
  bool importContents(json_t* root, const std::string& storageRoot = "",
                      int64_t sourceOwner = -1,
                      history::ModuleChange* replacement = nullptr,
                      const ExposureDefaults* importDefaults = nullptr);
  void saveBeek(const std::string& path);
  bool loadBeek(const std::string& path, int64_t sourceOwner = -1,
                bool convertAudio = false);
  void saveBeekDialog();
  std::string saveBeekVersion(const std::string& directory);
  void saveBeekVersionAction();
  void loadBeekDialog();
  bool generateDefaultPatch(int requestedCount = 0);
  bool regeneratePatch();
  bool growPatch(history::ComplexAction* parent = nullptr);
  void initializeBrowserPreview();
  std::vector<std::unique_ptr<engine::Module>> browserModules;
  std::string browserName;
  unsigned browserMemberCount = 0;
  void generateOnBrowserAdd();
  void renameMenu(ui::Menu* menu);
  WeakPtr<widget::Widget> nameEditor, moduleSetEditor;
  void editModuleSets();
  void editName();
  void useFingerprintName();
  void rename(const std::string& name, bool custom = true) {
    if (!module) return;
    auto* m = getModule<Module>();
    if (m->getPatchName() == name && m->hasCustomPatchName() == custom) return;
    auto* action = new RenameHistory(m, name, custom);
    m->restorePatchName(name, custom);
    APP->history->push(action);
  }
  bool nativeArrangeControl(Vec pos) {
    return getInput(Module::ACTIONS_INPUT)->box.contains(pos) ||
           (ownFrame->visible && ownFrame->box.contains(pos));
  }
  void onHover(const HoverEvent& e) override {
    if (arranging && !nativeArrangeControl(e.pos)) {
      aimArrangement(e.pos);
      arrangeCursor.set(customization.custom.active && arrangeFrom < 0 &&
                                newBlockBox().contains(e.pos)
                            ? GLFW_HAND_CURSOR
                        : hoveredCaption < 0 &&
                                (arrangeOver >= 0 || arrangeFrom >= 0)
                            ? ArrangeCursor::moveShape
                            : 0);
      e.consume(this);
      return;
    }
    arrangeCursor.set();
    frontLockHover = {-1, -1};
    if (modeHeaderAt(e.pos)) {
      e.consume(this);
      return;
    }
    if (auto* p = frontLockParameter(e.pos)) {
      frontLockHover = {p->id, p->paramId};
      e.consume(this);
      return;
    }
    if (module && addSelectionButton->visible &&
        addSelectionButton->box.contains(e.pos)) {
      e.consume(addSelectionButton);
      return;
    }
    ModuleWidget::onHover(e);
  }
  void onLeave(const LeaveEvent& e) override {
    arrangeCursor.set();
    frontLockHover = {-1, -1};
    hoveredCaption = -1;
    if (arrangeFrom < 0) arrangeOver = -1;
    ModuleWidget::onLeave(e);
  }
  void onHoverScroll(const HoverScrollEvent& e) override {
    if (arranging && arrangeFrom < 0 &&
        (APP->window->getMods() & RACK_MOD_MASK) == GLFW_MOD_SHIFT &&
        !nativeArrangeControl(e.pos)) {
      aimArrangement(e.pos);
      if (arrangeOver >= 0 && arrangeSlots[arrangeOver].key.isParam()) {
        auto k = arrangeSlots[arrangeOver].key;
        LabelKey key{k.module, 0, k.index};
        float delta = e.scrollDelta.y ? e.scrollDelta.y : e.scrollDelta.x;
        if (delta)
          setControlSize({key}, clamp(controlSize(key) + (delta > 0 ? 1 : -1),
                                      int(AutoSize), int(HugeSize)));
        e.consume(this);
        return;
      }
    }
    if ((arranging && !nativeArrangeControl(e.pos)) || modeHeaderAt(e.pos))
      return;
    if (frontLockParameter(e.pos)) {
      e.consume(this);
      return;
    }
    ModuleWidget::onHoverScroll(e);
  }
  void onButton(const ButtonEvent& e) override {
    if (arranging && (arrangeFrom >= 0 || !pressedCaption.empty() ||
                      !nativeArrangeControl(e.pos))) {
      arrangeButton(e);
      return;
    }
    if (modeHeaderAt(e.pos) && e.button == GLFW_MOUSE_BUTTON_LEFT) {
      e.consume(nullptr);
      if (e.action == GLFW_PRESS && modeDoneBox().contains(e.pos))
        finishPanelMode();
      return;
    }
    if (auto* p = frontLockParameter(e.pos)) {
      if (e.button == GLFW_MOUSE_BUTTON_LEFT) {
        if (e.action == GLFW_PRESS) toggleParameterLock(p->id, p->paramId);
        // A ModuleWidget target starts Rack's module drag, using a stale
        // drag offset because this click bypasses ModuleWidget::onButton.
        e.consume(nullptr);
        return;
      }
    }
    // Rack intercepts all clicks on selected modules before dispatching to
    // children. This action must also work with Beekapoo in the selection.
    if (module && addSelectionButton->visible &&
        addSelectionButton->box.contains(e.pos) &&
        e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS &&
        (e.mods & RACK_MOD_MASK) != GLFW_MOD_SHIFT) {
      auto click = e;
      click.pos -= addSelectionButton->box.pos;
      addSelectionButton->onButton(click);
      return;
    }
    ModuleWidget::onButton(e);
  }
  void duplicateAction(bool cables);
  json_t* portableJson();
  void copyClipboard();
  bool pasteJsonAction(json_t* root);
  bool pasteClipboardAction();
  void loadAction(std::string path);
  void save(std::string path);
  void wrapPresetMenu(ui::Menu* menu);
  void finishPortableRestore();
  void disconnectPanelAction();
  void prepareContainedSave() {
    for (auto& member : members)
      if (auto* w = find(member.id)) APP->engine->prepareSaveModule(w->module);
  }
  void deleteGroupAction();
  void pruneMissingMembers();
  void editSubpatch();
  void ejectAction(history::ComplexAction* parent = nullptr,
                   bool releaseShared = true);
  Vec editHomePosition() const;
  void focusEditedMembers(app::ModuleWidget* reveal = nullptr);
  void revealEditedModule(app::ModuleWidget* widget);
  void moveEditedMembers(bool near, bool recordHistory = true,
                         bool keepPosition = false);
  void closeEditSession();
  void forgetEditedMembers(const std::set<int64_t>& removed);
  json_t* editSessionState();
  void resumeEditSession(json_t* saved);
  void closeView() {
    closeEditSession();
    if (subview) {
      subview->setVisible(false);
      subview->requestDelete();
      subview = nullptr;
    }
  }
  std::string status = "Select modules, then right-click here";
  std::string generationError;
  Beekapoo(Module* m) {
    homeRack = APP->scene->rack;
    installDevWatcherToolbar();
    setModule(m);
    if (m) requestedWidth = m->panelWidth.load();
    if (m && m->freshDefault) {
      const auto& prefs = preferences();
      arrangeByModule = prefs.arrangement != 0;
      groupPortsByModule = prefs.arrangement == 2;
      m->hideControls.store(prefs.hideControls);
      m->lockExposure.store(prefs.lockExposure);
    }
    auto* panel = new ComputerscareSVGPanel;
    panel->setBackground(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/panels/ComputerscareBeekapooPanel.svg")));
    setPanel(panel);
    panel->visible = false;
    titleArtwork.setSvg(APP->window->loadSvg(
        asset::plugin(pluginInstance, "res/Beekapoo/title.svg")));
    titleInk = Rect(Vec(), titleArtwork.box.size);
    if (titleArtwork.svg && titleArtwork.svg->handle->shapes) {
      Vec minimum(INFINITY, INFINITY), maximum(-INFINITY, -INFINITY);
      for (auto* shape = titleArtwork.svg->handle->shapes; shape;
           shape = shape->next) {
        minimum.x = std::min(minimum.x, shape->bounds[0]);
        minimum.y = std::min(minimum.y, shape->bounds[1]);
        maximum.x = std::max(maximum.x, shape->bounds[2]);
        maximum.y = std::max(maximum.y, shape->bounds[3]);
      }
      titleInk = Rect(minimum, maximum - minimum);
    }
    logoArtwork.setSvg(APP->window->loadSvg(
        asset::plugin(pluginInstance, "res/Beekapoo/computerscare-logo.svg")));
    titleFrame = new PackedPanelBlock;
    titleFrame->configure(Rect(Vec(6, 4), Vec(168, 32)), 4, 1.1f, 809,
                          nvgRGB(200, 200, 200));
    addChild(titleFrame);
    ownFrame = new PackedPanelBlock;
    ownFrame->configure(Rect(Vec(6, 26), Vec(168, 100)), 4, 1.3f, 811,
                        nvgRGB(195, 195, 195));
    addChild(ownFrame);
    frame = new PackedPanelBlock;
    frame->configure(Rect(Vec(9, 140), Vec(342, 213)), 5, 1.8f, 719,
                     nvgRGB(204, 204, 204));
    addChild(frame);
    inputFrame = new PackedPanelBlock;
    inputFrame->configure(Rect(Vec(9, 253), Vec(165, 100)), 5, 2.f, 723,
                          nvgRGB(204, 204, 204));
    addChild(inputFrame);
    outputFrame = new PackedPanelBlock;
    outputFrame->configure(Rect(Vec(186, 253), Vec(165, 100)), 5, 2.f, 727,
                           nvgRGB(116, 116, 116));
    addChild(outputFrame);
    // Saved module IDs keep the artwork stable on reload. New instances and
    // duplicates get different shapes; browser artwork is randomized once.
    uint64_t identity = m && m->id >= 0 ? uint64_t(m->id) : random::u64();
    unsigned artworkSeed = unsigned(identity) ^ unsigned(identity >> 32);
    for (auto* block : {titleFrame, ownFrame, frame, inputFrame, outputFrame}) {
      unsigned seed = block->shapeSeed ^ artworkSeed;
      seed ^= seed >> 16;
      seed *= 0x7feb352du;
      seed ^= seed >> 15;
      seed *= 0x846ca68bu;
      block->shapeSeed = seed ^ (seed >> 16);
    }
    auto* show = new ActionButton;
    show->text = "Edit";
    show->caption = [this] {
      return (editShowsText ? "Edit " : "") +
             std::to_string(module ? members.size() : browserMemberCount);
    };
    show->configure(52, 24, 3, 2, .8f, 713);
    show->box.pos = Vec(15, 39);
    show->help = [] { return "Edit Subpatch in Rack"; };
    show->action = [this] { editSubpatch(); };
    show->pressed = [this] { return bool(editSession); };
    addChild(show);
    managementButtons.push_back(show);
    auto* save = new ActionButton;
    save->text = "Save";
    save->configure(44, 18, 1.1f, .8f, .8f, 716);
    save->icon = 12;
    save->help = [] { return quickSaveSubpatchLabel; };
    save->action = [this] { saveBeekVersionAction(); };
    save->pressed = [this] { return system::getTime() < savedPresetUntil; };
    addChild(save);
    managementButtons.push_back(save);
    addSelectionButton = new SelectionLogo;
    addSelectionButton->help = [] {
      return "Add selected modules to Beekapoo";
    };
    addSelectionButton->action = [this] {
      if (!canAddSelection()) return;
      addSelection();
    };
    addChild(addSelectionButton);
    regenerateButton = new ActionButton;
    regenerateButton->configure(14, 14, 1.1f, .8f, .8f, 718);
    regenerateButton->icon = 8;
    regenerateButton->help = [this] {
      return generationError.empty()
                 ? std::string("Generate new Subpatch\nActions CV ch 8")
                 : generationError + "\nActions CV ch 8";
    };
    regenerateButton->pressed = [this] {
      return system::getTime() < regeneratedUntil ||
             APP->event->getDraggedWidget() == regenerateButton;
    };
    regenerateButton->action = [this] {
      if (!regeneratePatch() && !generationError.empty()) editModuleSets();
    };
    addChild(regenerateButton);
    growPatchButton = new ActionButton;
    growPatchButton->configure(18, 18, 1.1f, .8f, .8f, 720);
    growPatchButton->icon = 9;
    growPatchButton->help = [] { return "Grow Subpatch\nActions CV ch 9"; };
    growPatchButton->action = [this] { growPatch(); };
    growPatchButton->pressed = [this] {
      return APP->event->getDraggedWidget() == growPatchButton;
    };
    growPatchButton->visible = false;
    addChild(growPatchButton);
    growButton = new ActionButton;
    growButton->configure(18, 18, 1.1f, .8f, .8f, 719);
    growButton->icon = 11;
    growButton->help = [] { return "Subpatch functions"; };
    growButton->action = [this] {
      if (!module) return;
      growButton->clearTooltip();
      auto* menu = createMenu<ButtonMenu>();
      menu->box.pos =
          growButton->getAbsoluteOffset(Vec(0, growButton->box.size.y));
      WeakPtr<Beekapoo> live = this;
      menu->addChild(createMenuItem("Edit Subpatch",
                                    menuShortcut(KeyAction::Edit), [live] {
                                      if (live) live->editSubpatch();
                                    }));
      menu->addChild(new ui::MenuSeparator);
      menu->addChild(createMenuLabel("Layout and controls"));
      appendArrangementMenu(menu);
      appendArrangeMenu(menu);
      appendLabelsMenu(menu);
      menu->addChild(new ui::MenuSeparator);
      menu->addChild(createMenuLabel("Controls"));
      menu->addChild(createMenuItem("Simplify exposed ports", "", [live] {
        if (live) live->compactSubpatch();
      }));
      appendClearExposureMenu(menu);
      appendExposureLock(menu);
      appendControlsVisibility(menu);
      menu->addChild(createMenuItem(
          "Unlock all params", "",
          [live] {
            if (live) live->unlockRandomization();
          },
          randomLocks.empty()));
      menu->addChild(new ui::MenuSeparator);
      menu->addChild(createMenuItem(quickSaveSubpatchLabel,
                                    menuShortcut(KeyAction::Save), [live] {
                                      if (live) live->saveBeekVersionAction();
                                    }));
      menu->addChild(createMenuItem("Save Subpatch...", "", [live] {
        if (live) live->saveBeekDialog();
      }));
      menu->addChild(new ui::MenuSeparator);
      menu->addChild(createMenuItem(
          "Clear all sequence steps", "",
          [live] {
            if (live) live->clearSequenceSteps();
          },
          sequence.steps.size() <= 1));
      menu->addChild(createMenuItem("Eject Subpatch", "", [live] {
        if (live) live->ejectAction();
      }));
    };
    addChild(growButton);
    const char* captions[] = {"Wiggle", "Randomize", "Initialize"};
    for (int row = 0; row < 2; ++row)
      for (int col = 0; col < 3; ++col) {
        int index = row * 3 + col;
        float x = 55 + col * 80, y = 73 + row * 28;
        auto* button = new ActionButton;
        button->text = captions[col];
        std::string fullHelp =
            std::string(captions[col]) +
            (row == 0 ? " exposed parameters" : " all member modules");
        if (row == 1 && col == 0) fullHelp = "Wiggle all Subpatch parameters";
        if (row == 1 && col == 1) fullHelp = "randomize all Subpatch modules";
        if (col < 2)
          fullHelp +=
              "\nActions CV ch " +
              std::to_string(Module::FIRST_ACTION_CHANNEL + col * 2 + row + 1);
        button->help = [fullHelp] { return fullHelp; };
        button->textSize = 12;
        button->configure(56, 23, 3, 2, .9f, 730 + index);
        button->box.pos = Vec(x, y);
        button->faceColor = COLOR_COMPUTERSCARE_GREEN;
        button->action = [this, index] { parameterAction(index, true); };
        button->pressed = [this, index, button] {
          return actionPulse[index] > 0 ||
                 APP->event->getDraggedWidget() == button;
        };
        addChild(button);
        actionButtons.push_back(button);
      }
    addParam(createParamCentered<ThemedSmallKnob>(Vec(328, 94), m,
                                                  Module::WIGGLE_AMOUNT));
    addParam(createParam<ThemedSmallKnob>(Vec(), m, Module::RANDOM_RANGE));
    for (int param : {Module::RANDOM_PROBABILITY, Module::WIGGLE_PROBABILITY})
      addParam(createParam<ScrambleKnob>(Vec(), m, param));
    addInput(createInput<ActionsCvJack>(Vec(), m, Module::ACTIONS_INPUT));
    if (m) {
      auto* saved = json_object_get(m->group, "ports");
      for (size_t i = 0; i < json_array_size(saved); ++i) {
        auto* route = json_object_get(json_array_get(saved, i), "route");
        if (json_is_integer(route))
          ensureInputEndpoints(json_integer_value(route));
      }
    }
    if (m) {
      auto* entries = json_object_get(m->pendingContents, "selectionPorts");
      for (size_t i = 0; i < json_array_size(entries); ++i) {
        auto* slot = json_object_get(json_array_get(entries, i), "slot");
        if (json_is_integer(slot))
          ensureInputEndpoints(json_integer_value(slot));
      }
    }
    createSequenceControls();
    auto* mappedControls = new MappedControls;
    mappedControls->owner = this;
    controls = mappedControls;
    arrangeEdit.icon = 3;
    arrangeEdit.configure(20, 20, 2.f, 1.f, .8f, 713);
    arrangeEdit.faceColor = nvgRGB(211, 211, 211);
    arrangeEdit.pressed = [this] { return bool(editSession); };
    modeDone.text = "Done";
    modeDone.textSize = 14;
    modeDone.faceColor = COLOR_COMPUTERSCARE_GREEN;
    modeDone.borderWidth = .9f;
    modeDone.configure(44, 23, 3.5f, 1.f, 1.2f, 1083);
    arrangeDrag = new ArrangeDrag;
    arrangeDrag->owner = this;
    addChild(arrangeDrag);
    addChild(controls);
    // Captions belong above the panel controls but below hover actions.
    lettering = new Lettering;
    lettering->owner = this;
    addChild(lettering);
    for (int kind = 0; kind < 3; ++kind) {
      const std::string singular = kind == 0   ? "parameter"
                                   : kind == 1 ? "input"
                                               : "output";
      for (int operation = 0; operation < 3; ++operation) {
        auto* button = new ActionButton;
        button->configure(16, 16, 1.1f, .8f, .8f, 770 + kind * 3 + operation);
        button->icon = operation == 0 ? 6 : operation == 1 ? 1 : 10;
        button->visible = false;
        button->help = [this, singular, operation] {
          if (arrangeByModule && groupPortsByModule)
            return std::string(operation == 0   ? "Expose"
                               : operation == 1 ? "Re-roll"
                                                : "Remove");
          if (operation == 0) return "Expose another " + singular;
          return operation == 1 ? "Re-roll exposed " + singular + "s"
                                : "Remove one exposed " + singular;
        };
        button->action = [this, kind, operation] {
          sectionControlAction(kind, operation);
        };
        button->pressed = [button] {
          return APP->event->getDraggedWidget() == button;
        };
        (operation == 0   ? sectionAddButtons
         : operation == 1 ? sectionRerollButtons
                          : sectionRemoveButtons)[kind] = button;
        addChild(button);
      }
    }
    leftHandle = new ComputerscareResizeHandle;
    leftHandle->box.size.x = 5;
    addChild(leftHandle);
    rightHandle = new ComputerscareResizeHandle;
    rightHandle->right = true;
    rightHandle->box.size.x = 5;
    addChild(rightHandle);
    for (auto* handle : {leftHandle, rightHandle})
      handle->resize = [this](Rect proposed, bool right) {
        resizePanel(proposed, right);
      };
    layoutControls();
    if (m && m->freshDefault && arrangeByModule) saveGroup();
    configureKeyboardHints();
    installRackHooks();
    if (!m) initializeBrowserPreview();
    if (m)
      m->captureContents = [this](bool external) {
        return portableContents(external);
      };
  }
  ~Beekapoo() override {
    releaseButtonKeys();
    shortcutPaint.reset();
    if (!module && controls) controls->clearChildren();
    if (auto* m = getModule<Module>()) {
      std::lock_guard<std::mutex> lock(m->stateMutex);
      m->captureContents = {};
    }
    closeView();
    for (const auto& port : ports)
      if (auto* source = originalPort(port))
        source->box.pos = port.originalPosition;
    std::vector<int64_t> owned;
    for (const auto& member : members) owned.push_back(member.id);
    if (module && !owned.empty()) queueSubpatchDeletion(module->id, owned);
    // The scene hook deletes siblings after native bulk-deletion traversals
    // finish. Destroying them here would invalidate Rack's selected list.
  }
  app::ModuleWidget* find(int64_t id) {
    ScopedSubviewRack mainScope(homeRack);
    auto* registered = APP && APP->scene ? homeRack->getModule(id) : nullptr;
    for (const auto& member : members)
      if (member.id == id) {
        if (!member.widget) return nullptr;
        auto* expected =
            member.holder ? static_cast<app::ModuleWidget*>(member.holder.get())
                          : member.widget.get();
        return registered == expected ? member.widget.get() : nullptr;
      }
    if (auto* holder = dynamic_cast<Holder*>(registered))
      return holder->original;
    return registered;
  }
  MemberCell memberCell(const Member& member) const {
    auto grid = ((member.position - RACK_OFFSET) / RACK_GRID_SIZE).round();
    float width = member.widget->box.size.x / RACK_GRID_WIDTH;
    return {int(grid.x), int(grid.y), int(std::round(width))};
  }
  Vec nextMemberPosition(size_t existingCount) const {
    std::vector<MemberCell> cells;
    for (size_t i = 0; i < existingCount; ++i)
      if (members[i].widget) cells.push_back(memberCell(members[i]));
    if (cells.empty()) return box.pos + Vec(0, RACK_GRID_HEIGHT);
    auto next = nextMemberCell(cells);
    return RACK_OFFSET + Vec(next.x, next.row) * RACK_GRID_SIZE;
  }
  void placeAddedMembers(size_t first) {
    if (first >= members.size()) return;
    // A closed subpatch may have been imported with a different rack origin.
    // Append the selected modules as a block, retaining their arrangement.
    Vec origin(INFINITY, INFINITY);
    for (size_t i = first; i < members.size(); ++i)
      origin = origin.min(members[i].position);
    const Vec offset = nextMemberPosition(first) - origin;
    for (size_t i = first; i < members.size(); ++i)
      members[i].position += offset;
  }
  void saveGroup() {
    auto* m = getModule<Module>();
    if (!m) return;
    if (!customization.looks.overrides.empty() ||
        !customization.sizes.empty() || !customization.custom.blocks.empty() ||
        !customization.labels.empty() || !customization.order.saved.empty()) {
      std::set<int64_t> ids;
      for (const auto& member : members) ids.insert(member.id);
      customization.retainMembers([&](int64_t id) { return ids.count(id); });
    }
    if (members.empty() && !editSession && generation.version == 0 &&
        !arrangeByModule && !customization.looks.hasPanelSettings()) {
      m->publishSequence(SequenceBank());
      m->saveGroup(nullptr);
      return;
    }
    auto* root = json_object();
    if (auto* record = generation.toJson())
      json_object_set_new(root, "generation", record);
    customization.write(root);
    writeLayouts(root, layouts);
    json_object_set_new(root, "owner", json_integer(m->id));
    if (auto* editing = editSessionState())
      json_object_set_new(root, "editing", editing);
    json_object_set_new(root, "expanded", json_boolean(expanded));
    json_object_set_new(root, "captureNewModules",
                        json_boolean(captureNewModules));
    json_object_set_new(root, "hasEditPlacement",
                        json_boolean(hasEditPlacement));
    json_object_set_new(root, "markMembers", json_boolean(markMembers));
    {
      auto& source = randomLocks;
      auto* locks = json_array();
      for (auto it = source.begin(); it != source.end();) {
        auto* child = find(it->first);
        if (!child || !contains(child->module) ||
            (it->second >= 0 &&
             it->second >= int(child->module->params.size()))) {
          it = source.erase(it);
          continue;
        }
        json_array_append_new(
            locks, json_pack("{s:I,s:i}", "module", (json_int_t)it->first,
                             "param", it->second));
        ++it;
      }
      json_object_set_new(root, "randomLocks", locks);
    }
    publishSequence();
    json_object_set_new(root, "sequence", sequenceJson());
    json_object_set_new(root, "arrangeByModule", json_boolean(arrangeByModule));
    json_object_set_new(root, "groupPortsByModule",
                        json_boolean(groupPortsByModule));
    auto* list = json_array();
    for (const auto& member : members)
      json_array_append_new(
          list,
          json_pack("{s:I,s:f,s:f}", "id", (json_int_t)member.id, "x",
                    (double)member.position.x, "y", (double)member.position.y));
    json_object_set_new(root, "members", list);
    auto* panelCables = json_array();
    for (auto id : panelCableIds)
      json_array_append_new(panelCables, json_integer(id));
    json_object_set_new(root, "panelCables", panelCables);
    auto* routed = json_array();
    for (auto id : routedCableIds)
      json_array_append_new(routed, json_integer(id));
    json_object_set_new(root, "routedCables", routed);
    auto* internalCables = json_array();
    for (auto id : internalCableIds)
      json_array_append_new(internalCables, json_integer(id));
    json_object_set_new(root, "internalCables", internalCables);
    auto* positions = json_array();
    for (const auto& p : subpatchPositions)
      json_array_append_new(
          positions, json_pack("{s:I,s:f,s:f}", "id", (json_int_t)p.first, "x",
                               double(p.second.x), "y", double(p.second.y)));
    json_object_set_new(root, "subpatchPositions", positions);
    list = json_array();
    for (const auto& port : ports) {
      auto* item =
          json_pack("{s:I,s:i,s:b,s:i,s:I}", "module", (json_int_t)port.id,
                    "port", port.portId, "input", port.input, "route",
                    port.route, "bridge", (json_int_t)port.bridge);
      if (port.shared.key >= 0) {
        json_object_set_new(item, "shared", json_integer(port.shared.key));
        json_object_set_new(item, "label",
                            json_string(port.shared.label.c_str()));
        auto* targets = json_array();
        for (const auto& to : port.shared.extra)
          json_array_append_new(
              targets,
              json_pack("{s:I,s:i,s:I}", "module", json_int_t(to.id), "port",
                        to.port, "bridge", json_int_t(to.bridge)));
        json_object_set_new(item, "targets", targets);
        auto* incoming = json_array();
        for (auto* cw : homeRack->getCompleteCables())
          if (inputRoute(cw->cable) == &port)
            json_array_append_new(incoming, json_integer(cw->cable->id));
        json_object_set_new(item, "incoming", incoming);
      }
      json_array_append_new(list, item);
    }
    json_object_set_new(root, "ports", list);
    list = json_array();
    for (const auto& param : parameters)
      json_array_append_new(
          list, json_pack("{s:I,s:i}", "module", (json_int_t)param.id, "param",
                          param.paramId));
    json_object_set_new(root, "parameters", list);
    m->saveGroup(root);
  }
  Vec parkingPosition() {
    // Stage full-size widgets just below the visible rack while importing or
    // growing a subpatch. positionHiddenMembers() places the final holders.
    float bottom = box.pos.y + box.size.y;
    for (auto* w : homeRack->getModules())
      if (w->visible) bottom = std::max(bottom, w->box.getBottom());
    return Vec(box.pos.x, bottom);
  }
  void positionHiddenMembers(bool membershipChanged = false) {
    if (expanded || members.empty()) return;
    auto widgets = homeRack->getModules();
    float top = box.pos.y;
    for (auto* w : widgets)
      if (w->visible) top = std::min(top, w->box.pos.y);
    const float topRow = std::floor((top - RACK_OFFSET.y) / RACK_GRID_HEIGHT);
    const bool browserOpen = APP->scene->browser->isVisible();
    const bool parking = std::isfinite(browserParkingRow);
    const bool draggingModule = dynamic_cast<app::ModuleWidget*>(
                                    APP->event->getDraggedWidget()) != nullptr;
    // Park the whole group clear of browser drops. A temporary neighbor change
    // can interrupt expander audio or reset state before placement is repaired.
    // Rack hides the browser on selection, before the new module is dropped.
    if (browserOpen && !parking) {
      const float viewportTop =
          std::floor(APP->scene->rackScroll->getGridOffset().y);
      browserParkingRow = RACK_OFFSET.y + (std::min(topRow, viewportTop) - 10) *
                                              RACK_GRID_HEIGHT;
    } else if (!browserOpen && !draggingModule) {
      browserParkingRow = NAN;
    }

    // Keep the normal hidden row nearby to limit Zoom to Fit's extent.
    const float row = std::isfinite(browserParkingRow)
                          ? browserParkingRow
                          : RACK_OFFSET.y + (topRow - 1) * RACK_GRID_HEIGHT;
    bool dirty = membershipChanged;
    for (const auto& member : members)
      if (auto* holder = member.holder.get()) {
        const bool displaced = holder->box.pos != holder->hiddenPosition;
        dirty |= holder->hiddenPosition.y != row || displaced;
        if (membershipChanged || !holder->hiddenPosition.isFinite()) continue;
        dirty |= !holder->expanderNeighborsMatch();
      }
    if (!dirty) return;
    float x = RACK_OFFSET.x +
              std::round((box.pos.x - RACK_OFFSET.x) / RACK_GRID_WIDTH) *
                  RACK_GRID_WIDTH;
    for (auto* w : widgets)
      if (w->box.pos.y == row && !contains(w->module))
        x = std::max(x, w->box.getRight() + RACK_GRID_WIDTH);
    std::vector<MemberCell> cells;
    std::vector<Holder*> holders;
    for (const auto& member : members)
      if (member.widget && member.holder) {
        cells.push_back(memberCell(member));
        holders.push_back(member.holder.get());
      }
    auto columns = hiddenMemberColumns(cells);
    std::map<int, int64_t> idsByColumn;
    for (size_t i = 0; i < holders.size(); ++i)
      idsByColumn.emplace(columns[i], holders[i]->module->id);
    auto neighborAt = [&](int column) {
      auto neighbor = idsByColumn.find(column);
      return neighbor == idsByColumn.end() ? int64_t(-1) : neighbor->second;
    };
    for (size_t i = 0; i < holders.size(); ++i) {
      auto* holder = holders[i];
      holder->expectedLeft = neighborAt(columns[i] - 1);
      holder->expectedRight = neighborAt(columns[i] + 1);
      holder->hiddenPosition = Vec(x + columns[i] * RACK_GRID_WIDTH, row);
      holder->box.pos = holder->hiddenPosition;
      holder->box.size = Vec(RACK_GRID_WIDTH, 0);
    }
    // Rack owns expander links. Refresh after every holder is in place.
    if (!holders.empty())
      homeRack->requestModulePos(holders.front(), holders.front()->box.pos);
  }
  void pack() {
    expanded = false;
    controls->visible = true;
    knownCableIds.clear();
    for (auto* cw : homeRack->getCompleteCables()) {
      knownCableIds.insert(cw->cable->id);
      if (contains(cw->cable->inputModule) &&
          contains(cw->cable->outputModule) &&
          !panelCableIds.count(cw->cable->id))
        internalCableIds.insert(cw->cable->id);
    }
    auto* rack = homeRack;
    for (auto& member : members) {
      auto* w = member.widget.get();
      auto* holder = member.holder.get();
      if (!w || !w->parent) continue;
      if (!holder) {
        auto* parent = w->parent;
        rack->select(w, false);
        parent->removeChild(w);
        holder = new Holder(w);
        // Register hidden holders directly in Rack. The visible panel can
        // have a different parent during view transitions, so it is not a
        // reliable sibling anchor. Hidden holders need no relative z-order.
        rack->getModuleContainer()->addChildBottom(holder);
        member.holder = holder;
      }
      rack->select(holder, false);
      holder->visible = false;
      w->visible = false;
    }
    positionHiddenMembers(true);
  }
  static Rect frameContent(const phlooper::WarpedBlock* block) {
    return Rect(
        block->box.pos + Vec(4, 4),
        Vec(std::max(0.f, block->box.size.x - block->depth - 8),
            std::max(0.f, block->box.size.y - block->depth * .65f - 6.5f)));
  }
  void stylePackedBlock(phlooper::WarpedBlock* block, unsigned role,
                        bool memberBlock = false) {
    auto* section = static_cast<PackedPanelBlock*>(block);
    section->skin = sectionSkin(appearance, role);
    block->shapeSeed =
        unsigned(section->skin.seed ^ (section->skin.seed >> 32));
    block->screwup = block == titleFrame ? 2.f : 2.6f;
    auto inset = [&](unsigned corner) {
      unsigned bits = block->shapeSeed + corner * 0x9e3779b9u;
      bits ^= bits >> 16;
      bits *= 0x7feb352du;
      bits ^= bits >> 15;
      return float(bits & 1023u) / 1023.f * 1.2f;
    };
    // Inward corner offsets vary the dimensions and slant without ever
    // pushing the full silhouette past its fitted drawing bounds.
    block->cornerOffsets = {Vec(inset(1), inset(2)), Vec(-inset(3), inset(4)),
                            Vec(-inset(5), -inset(6)),
                            Vec(inset(7), -inset(8))};
    float topSlope = (block == titleFrame ? 1.3f : 2.f) + inset(10);
    float bottomSlope = (block == titleFrame ? 1.3f : 2.f) + inset(11);
    // Independent slopes on the long edges make trapezoids rather than
    // just adding small corner noise to otherwise horizontal sections.
    block->cornerOffsets[(block->shapeSeed & 1u) ? 0 : 1].y += topSlope;
    block->cornerOffsets[(block->shapeSeed & 2u) ? 2 : 3].y -= bottomSlope;
    block->depth = (memberBlock ? 2.5f : 3.6f) + inset(9);
  }
  void finishFrames() {
    // Tile the whole face without changing the control grid. Empty space
    // belongs to the nearest section, never a separate panel backdrop.
    float width = box.size.x, height = box.size.y;
    float headerBottom = ownFrame->box.pos.y - 4;
    float portsTop = height;
    if (inputFrame->visible) portsTop = inputFrame->box.pos.y - 4;
    if (outputFrame->visible)
      portsTop = std::min(portsTop, outputFrame->box.pos.y - 4);
    float ownBottom = controlsHidden   ? headerBottom
                      : frame->visible ? frame->box.pos.y - 4
                                       : portsTop;
    titleFrame->box = Rect(Vec(), Vec(width, headerBottom));
    ownFrame->box =
        Rect(Vec(0, headerBottom), Vec(width, ownBottom - headerBottom));
    if (frame->visible)
      frame->box = Rect(Vec(0, ownBottom), Vec(width, portsTop - ownBottom));
    if (inputFrame->visible && outputFrame->visible) {
      bool beside =
          std::abs(inputFrame->box.pos.y - outputFrame->box.pos.y) < 1;
      if (beside) {
        float split =
            (inputFrame->box.getRight() + outputFrame->box.pos.x) * .5f;
        inputFrame->box = Rect(Vec(0, portsTop), Vec(split, height - portsTop));
        outputFrame->box =
            Rect(Vec(split, portsTop), Vec(width - split, height - portsTop));
      } else {
        float split =
            (inputFrame->box.getBottom() + outputFrame->box.pos.y) * .5f;
        inputFrame->box = Rect(Vec(0, portsTop), Vec(width, split - portsTop));
        outputFrame->box = Rect(Vec(0, split), Vec(width, height - split));
      }
    } else {
      auto* ports = inputFrame->visible ? inputFrame : outputFrame;
      if (ports->visible)
        ports->box = Rect(Vec(0, portsTop), Vec(width, height - portsTop));
    }
    unsigned role = 0;
    for (auto* block : {titleFrame, ownFrame, frame, inputFrame, outputFrame}) {
      stylePackedBlock(block, role++);
      if (block == ownFrame) {
        block->depth = 1.2f;
        block->faceColor = nvgRGB(214, 214, 214);
      }
    }
    applyTheme(true);
  }
  struct HeaderLayout {
    Rect artwork, logo, selector, actions;
    std::array<Rect, 3> buttons{};
    float height = 0;
    bool text = false, showSelector = false, editIconOnly = false;
    std::array<bool, 3> visible{{true, true, true}};
  };
  static HeaderLayout headerLayout(float width, int members, int steps = 1,
                                   bool /*hideControls*/ = false,
                                   bool compact = false) {
    HeaderLayout result;
    const float gap = 3, available = width - 12;
    const float menuWidth = width < 75 ? 14.f : 18.f;
    const float columnWidth = std::max(16.f, menuWidth);
    const bool stacked = width < 210;
    if (steps > 1) {
      // The counter spans the Edit/Save pair. On narrow panels keep CV
      // on the left, clear of the mode header's instructions and Done.
      const float top = stacked ? 30.f : 5.f;
      const float h = stacked ? 16.f : 18.f;
      const float bottom = stacked ? 49.f : 29.f;
      const float margin = width < 60 ? 1.f : 5.f;
      const float right = width - (width < 75 ? 4.f : stacked ? 9.f : 8.f);
      const float pairX = margin + columnWidth + gap;
      const float edit = 18.f + 8.f * std::to_string(members).size();
      const float desired =
          std::max((compact ? 18.f : edit) + gap + 18.f,
                   22.f + 10.f * std::to_string(steps).size());
      const float budget = stacked ? right - pairX - (width >= 75 ? 19.f : 0.f)
                                   : width - 52 - columnWidth - 90;
      const float span = std::min(budget, desired);
      const float cvX = stacked ? margin : right - 52 - gap - columnWidth;
      const float x = stacked ? pairX : cvX - gap - span;
      result.actions = Rect(cvX + (columnWidth - 16) * .5f, top, 16, 16);
      result.buttons[2] =
          Rect(cvX + (columnWidth - menuWidth) * .5f, bottom, menuWidth, h);
      result.showSelector = true;
      result.selector = Rect(x, top, span, h);
      result.visible[0] = width >= 75;
      result.visible[1] = span >= 39 && result.visible[0];
      float editSpace = span - (result.visible[1] ? gap + 18 : 0);
      result.editIconOnly = compact || editSpace < edit;
      result.buttons[0] = Rect(x, bottom, editSpace, h);
      result.buttons[1] = Rect(x + editSpace + gap, bottom, 18, h);
      if (stacked) {
        result.artwork = Rect(6, 4, available, 23);
        // At 3 and 4 HP the logo occupies the second row below the counter.
        float logoWidth =
            std::min(56.f, right - x - (result.visible[0] ? span + gap : 0));
        float logoTop = result.visible[0] ? top : bottom;
        result.logo =
            Rect(right - logoWidth, logoTop, logoWidth, bottom + h - logoTop);
      } else {
        result.logo = Rect(right - 52, top, 52, 42);
        result.artwork = Rect(6, top, x - 10, 42);
      }
      result.height = bottom + h + (stacked ? 5 : 8);
      return result;
    }
    if (stacked) {
      result.visible = {{false, false, true}};
      result.artwork = Rect(Vec(6, 5), Vec(available, 24));
      const float rowTop = 32, rowHeight = 28;
      const float left = width < 60 ? 1.f : 6.f;
      const float controlGap = width < 60 ? 1.f : 3.f;
      const float rightMargin = width < 60 ? 3.f : 9.f;
      result.actions =
          Rect(Vec(left, rowTop + (rowHeight - 16) * .5f), Vec(16, 16));
      result.buttons[2] = Rect(Vec(result.actions.getRight() + controlGap,
                                   rowTop + (rowHeight - 18) * .5f),
                               Vec(menuWidth, 18));
      const float logoWidth = std::min(
          56.f, std::max(5.f, width - rightMargin -
                                  result.buttons[2].getRight() - controlGap));
      result.logo = Rect(Vec(width - rightMargin - logoWidth, rowTop),
                         Vec(logoWidth, rowHeight));
      if (width > 90) {
        const float digits = std::to_string(members).size();
        const float minLogo = 28;
        auto fits = [&](float edit, float save) {
          return result.buttons[2].getRight() + controlGap + edit +
                     (save > 0 ? controlGap + save : 0) + controlGap + minLogo +
                     rightMargin <=
                 width;
        };
        float edit = 0, save = 0;
        if (fits(46 + 5 * digits, 40)) {
          result.text = true;
          edit = 46 + 5 * digits;
          save = 40;
        } else if (fits(18 + 8 * digits, 18)) {
          edit = 18 + 8 * digits;
          save = 18;
        } else if (fits(18 + 8 * digits, 0)) {
          edit = 18 + 8 * digits;
        }
        float end = result.actions.getRight();
        for (int i = 0; i < 2; ++i) {
          const float size = i == 0 ? edit : save;
          result.visible[i] = size > 0;
          if (size > 0) {
            result.buttons[i] =
                Rect(Vec(end + controlGap, rowTop + (rowHeight - 18) * .5f),
                     Vec(size, 18));
            end = result.buttons[i].getRight();
          }
        }
        result.buttons[2].pos.x = end + controlGap;
        end = result.buttons[2].getRight();
        result.logo.size.x =
            std::min(56.f, width - rightMargin - end - controlGap);
        result.logo.pos.x = width - rightMargin - result.logo.size.x;
      }
      if (width >= 90 && !result.visible[0]) {
        // Keep Edit and the count legible on compact panels.
        const float centerY = width == 90 ? 41.f : 46.f;
        const float logoSize = std::min(32.f, width - 74.f);
        result.visible[0] = true;
        result.actions = Rect(Vec(3, centerY - 8), Vec(16, 16));
        result.logo =
            Rect(Vec(width - (width == 90 ? 5.f : rightMargin) - logoSize,
                     centerY - 10),
                 Vec(logoSize, 20));
        result.buttons[2] =
            Rect(Vec(result.logo.pos.x - 2 - menuWidth, centerY - 9),
                 Vec(menuWidth, 18));
        result.buttons[0] =
            Rect(Vec(21, centerY - 9), Vec(result.buttons[2].pos.x - 23, 18));
      } else if (width < 90) {
        const float centerY = 41;
        const float logoSize = std::min(24.f, width - 16 - menuWidth - 5);
        // Keep the CV jack and menu at their actual widths even at 3 HP.
        const float space = (width - 3 - 16 - menuWidth - logoSize) / 4;
        result.actions = Rect(Vec(space, centerY - 8), Vec(16, 16));
        result.buttons[2] =
            Rect(Vec(result.actions.getRight() + space, centerY - 9),
                 Vec(menuWidth, 18));
        result.logo =
            Rect(Vec(result.buttons[2].getRight() + space, centerY - 10),
                 Vec(logoSize, 20));
      }
      result.height = result.logo.getBottom() + (width <= 90 ? 6 : 8);
      return result;
    }
    const float height = 42.f;
    result.logo = Rect(width - 60, 5, 52, height);
    result.text = width >= 240 && !compact;
    result.editIconOnly = compact;
    const float editWidth =
        result.text ? 46.f + 5.f * std::to_string(members).size()
        : compact   ? 18.f
                    : 18.f + 8.f * std::to_string(members).size();
    const float rightX = result.logo.pos.x - 1 - columnWidth;
    const float gridX = rightX - gap - editWidth;
    const float bottom = result.logo.getBottom() - 18;
    result.actions = Rect(rightX + (columnWidth - 16) * .5f, 5, 16, 16);
    result.buttons[2] = Rect(rightX, bottom, menuWidth, 18);
    result.buttons[0] = Rect(gridX, 5, editWidth, 18);
    result.buttons[1] = Rect(gridX, bottom, editWidth, 18);
    result.artwork = Rect(6, 5, gridX - 10, height);
    result.height =
        std::max(result.logo.getBottom(), result.artwork.getBottom()) + 8;
    return result;
  }
  static float fitHeaderTitle(NVGcontext* vg, const std::string& name,
                              Vec size) {
    return drawing::fitHeaderTitle(vg, name, size);
  }

  float layoutHeaderControls(float width) {
    addSelectionButton->setAvailable(canAddSelection());
    auto plan =
        headerLayout(width, module ? members.size() : browserMemberCount,
                     int(sequence.steps.size()), controlsHidden);
    if (width >= 210 && APP->window) {
      std::string name =
          module ? getModule<Module>()->displayPatchName(appearance.modules)
                 : browserName;
      name = titleText.get(name, appearance.modules);
      auto* vg = APP->window->vg;
      nvgSave(vg);
      nvgFontFaceId(
          vg, computerscare::type::handle(computerscare::type::Face::Display));
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      auto full = drawing::layoutHeaderTitle(vg, name, plan.artwork.size);
      auto compactPlan =
          headerLayout(width, module ? members.size() : browserMemberCount,
                       int(sequence.steps.size()), controlsHidden, true);
      auto compactTitle =
          drawing::layoutHeaderTitle(vg, name, compactPlan.artwork.size);
      if ((full.fontSize < 18 || full.lines.size() > 1) &&
          ((plan.text && full.lines.size() > 1) ||
           compactTitle.fontSize > full.fontSize + .5f))
        plan = compactPlan;
      nvgRestore(vg);
    }
    if (panelMode() == PanelMode::Normal && width < 210 &&
        (module ? getModule<Module>()->getPatchName().empty()
                : browserName.empty())) {
      plan.artwork.size.y = 0;
      plan.logo.pos.y -= 27;
      plan.actions.pos.y -= 27;
      if (plan.showSelector) plan.selector.pos.y -= 27;
      for (int i = 0; i < 3; ++i)
        if (plan.visible[i]) plan.buttons[i].pos.y -= 27;
      plan.height =
          plan.showSelector ? plan.height - 27 : plan.logo.getBottom() + 8;
    }
    headerArtworkArea = plan.artwork;
    headerLogoArea = plan.logo;
    addSelectionButton->box = logoTarget();
    editShowsText = plan.text;
    const int icons[] = {3, 12};
    for (int i = 0; i < 2; ++i) {
      auto* button = managementButtons[i];
      button->visible = plan.visible[i];
      if (!button->visible) button->clearTooltip();
      button->icon = icons[i];
      button->iconMagnification = i == 1 && !plan.text ? .65f : 1.f;
      button->iconAndText = i == 0 ? !plan.editIconOnly : plan.text;
      // At the narrowest widths reserve the face for the count instead of
      // squeezing the digits between the eye and the perspective border.
      int digits =
          std::to_string(module ? members.size() : browserMemberCount).size();
      if (i == 0 && !plan.text && !plan.editIconOnly &&
          plan.buttons[i].size.x < 17.f + 8.f * digits) {
        button->icon = -1;
        button->iconAndText = false;
        button->textInset = 2;
      }
      button->textSize = plan.text ? 10 : 13;
      button->iconTextInset = plan.text ? 17 : 13;
      button->faceColor = nvgRGB(214, 214, 214);
      button->textColor = nvgRGB(45, 45, 45);
      button->upDepth = 1.1f;
      button->downDepth = .8f;
      button->box = plan.buttons[i];
    }
    stepSelector->visible = plan.showSelector;
    if (!stepSelector->visible) stepSelector->clearTooltip();
    stepSelector->box = plan.selector;
    stepSelector->textSize = 10;
    managementButtons[0]->shapeSeed =
        uint32_t(appearance.modules ^ appearance.manufacturerTypes);
    growButton->shapeSeed =
        uint32_t(appearance.types ^ appearance.manufacturers);
    growButton->box = plan.buttons[2];
    growButton->visible = true;
    getInput(Module::ACTIONS_INPUT)->box.pos = plan.actions.pos;
    return plan.height;
  }
  struct OwnControlLayout {
    std::array<Vec, 6> positions{};
    std::array<int, 5> order{{0, 1, 2, 3, 4}};
    std::array<Vec, 4> knobs{};
    std::array<bool, 4> knobVisible{};
    Vec grow;
    bool growVisible = false;
    int knobCount = 0;
    std::array<Vec, 7> sequence{};
    std::array<bool, 7> sequenceVisible{};
    int sequenceCount = 0;
    bool twoRows = false, inlineRow = false;
    float height = 0;
    int columns = 0;
    float size = 18;
  };
  static OwnControlLayout ownControlLayout(float width) {
    OwnControlLayout r;
    float margin = width < 60 ? 5.f : 6.f;
    float gap = width < 60 ? 1.f : 2.f;
    constexpr float groupGap = 4.f;
    constexpr float probabilityKnobExtra = 3.f;
    r.inlineRow = width >= 2 * margin + StripControlCount * (18 + gap) +
                               3 * groupGap + 2 * probabilityKnobExtra;
    r.twoRows = width >= 255 && !r.inlineRow;
    int count = r.inlineRow || r.twoRows ? StripControlCount
                                         : clamp(int((width - 2 * margin) / 20),
                                                 2, int(StripControlCount));
    float x = margin, y = 3;
    for (int i = 0; i < count; ++i) {
      int id = r.inlineRow ? inlineControlStripOrder[i] : controlStripOrder[i];
      Vec pos;
      if (r.twoRows) {
        // Range knobs sit beneath their action pairs. The fixed order reads
        // across the first eight slots, then the nine below.
        const float topX[] = {6, 26, 50, 70, 94, 120, 140, 160};
        const float bottomX[] = {6, 26, 50, 70, 94, 120, 140, 160, 180};
        pos = i < 8 ? Vec(topX[i], 4) : Vec(bottomX[i - 8], 27);
      } else {
        if (r.inlineRow &&
            (id == WiggleRange || id == NewSubpatch || id == ClockEnabled))
          x += groupGap;
        if (x + 18 > width - margin) {
          x = margin;
          y += 21;
        }
        pos = Vec(x, y);
        x += 18 + gap;
        if (r.inlineRow && (id == WiggleProbability || id == RandomProbability))
          x += probabilityKnobExtra;
      }
      if (id <= NewSubpatch) {
        r.order[r.columns] = id;
        r.positions[r.columns++] = pos;
      } else if (id == GrowSubpatch) {
        r.grow = pos;
        r.growVisible = true;
      } else if (id <= RandomProbability) {
        const int indices[] = {2, 3, 0, 1};
        int index = indices[id - WiggleRange];
        r.knobs[index] = pos;
        r.knobVisible[index] = true;
        ++r.knobCount;
      } else {
        int index = id - ClockEnabled;
        r.sequence[index] = pos;
        r.sequenceVisible[index] = true;
        ++r.sequenceCount;
      }
    }
    r.positions[5] = Vec(width - margin - 16, r.twoRows ? 5 : y + 1);
    r.height = r.twoRows ? 50 : y + 23;
    return r;
  }
  static float tinyOwnHeight(float width, bool hidden = false) {
    return hidden ? 0.f : ownControlLayout(width).height;
  }
  float layoutOwnControls(float width, float top) {
    getParam(Module::WIGGLE_AMOUNT)->visible = false;
    for (auto* button : actionButtons) button->visible = false;
    regenerateButton->visible = false;
    auto plan = controlsHidden ? OwnControlLayout{} : ownControlLayout(width);
    growPatchButton->visible = plan.growVisible;
    growPatchButton->box = Rect(plan.grow + Vec(0, top), Vec(18, 18));
    if (!growPatchButton->visible) growPatchButton->clearTooltip();
    const std::array<ActionButton*, 5> buttons = {
        actionButtons[Module::polyAction(0)],
        actionButtons[Module::polyAction(1)],
        actionButtons[Module::polyAction(2)],
        actionButtons[Module::polyAction(3)], regenerateButton};
    for (int i : {0, 1, 3, 4}) actionButtons[i]->icon = i % 3;
    for (int i = 0; i < plan.columns; ++i) {
      int action = plan.order[i];
      auto* button = buttons[action];
      button->visible = true;
      button->iconAndText = false;
      button->textSize = 9;
      bool all = action == 1 || action == 3;
      button->faceColor = all ? nvgRGB(92, 92, 92) : nvgRGB(214, 214, 214);
      button->textColor = all ? nvgRGB(242, 242, 242) : nvgRGB(45, 45, 45);
      button->upDepth = 1.1f;
      button->downDepth = .8f;
      button->box = Rect(plan.positions[i] + Vec(0, top), Vec(18, 18));
    }
    const int knobIds[] = {Module::RANDOM_RANGE, Module::RANDOM_PROBABILITY,
                           Module::WIGGLE_RANGE, Module::WIGGLE_PROBABILITY};
    for (int i = 0; i < 4; ++i) {
      auto* knob = getParam(knobIds[i]);
      knob->visible = plan.knobVisible[i];
      if (knob->visible) {
        float offset = plan.inlineRow ? (18 - knob->box.size.y) * .5f : 0;
        knob->box.pos = plan.knobs[i] + Vec(0, top + offset);
      }
    }
    auto* jack = getInput(Module::ACTIONS_INPUT);
    jack->visible = true;
    twoRowControls = plan.twoRows;
    for (int i = 0; i < 7; ++i) {
      auto* button = sequenceButtons[i];
      button->visible = plan.sequenceVisible[i];
      if (!button->visible) button->clearTooltip();
      button->box = Rect(plan.sequence[i] + Vec(0, top), Vec(18, 18));
      button->iconAndText = false;
    }
    if (controlsHidden) {
      for (auto* button : actionButtons) button->clearTooltip();
      regenerateButton->clearTooltip();
    }
    ownFrame->visible = !controlsHidden;
    ownFrame->box = Rect(Vec(6, top), Vec(width - 12, plan.height));
    responsive.ownColumns = plan.columns;
    responsive.ownHeight = plan.height;
    return plan.height;
  }
  static float minimumJackWidth(int inputs, int outputs, int parameterCount = 0,
                                int memberCount = 9, bool hideControls = false,
                                int steps = 1) {
    // Fixed action inputs are budgeted above, not in the exposed-port rows.
    inputs = std::max(0, inputs - 6);
    for (int width = 45; width < 30000; width += 15) {
      float top = 4 +
                  headerLayout(width, memberCount, steps, hideControls).height +
                  tinyOwnHeight(width, hideControls);
      if (compactPanelLayout(width, 368 - top, parameterCount, inputs, outputs)
              .fits)
        return width;
    }
    return 30000;
  }
  std::map<PanelKey, std::pair<float, float>> previousParamCenters;
  void layoutMappedParameters(
      const std::vector<widget::Widget*>& knobs,
      const std::map<widget::Widget*, std::pair<std::string, std::string>>&
          names,
      float top, float bottom, const Rect* region = nullptr) {
    float contentWidth = region ? region->size.x : box.size.x;
    std::vector<widget::Widget*> active;
    std::vector<ParamLayoutItem> metadata;
    std::map<engine::Module*, int> moduleOrder;
    for (const auto& member : members)
      if (auto* w = find(member.id))
        moduleOrder.emplace(w->module, int(moduleOrder.size()));
    for (auto* item : knobs) {
      if (!item) continue;
      auto* param = dynamic_cast<app::ParamWidget*>(item);
      if (!param) continue;
      item->visible = false;
      if (!moduleOrder.count(param->module))
        moduleOrder[param->module] = int(moduleOrder.size());
      auto name = names.find(item);
      metadata.push_back(
          {name == names.end() ? "Parameter" : name->second.first,
           moduleOrder[param->module]});
      active.push_back(item);
    }
    for (size_t i = 0; i < active.size(); ++i) {
      auto* q = static_cast<app::ParamWidget*>(active[i]);
      int choice = controlSize({q->module->id, 0, q->paramId});
      LabelKey lookKey{q->module->id, 0, q->paramId};
      if (auto* knob = dynamic_cast<ParametricKnob*>(q)) {
        knob->chooseFace(customization.looks.style(lookKey).kind, choice,
                         customization.looks.knobFinish(lookKey));
        if (!region) knob->setDark(darkPanel());
      }
      if (auto* button = dynamic_cast<ExposedSwitch*>(q)) {
        button->faceKind = customization.looks.style(lookKey).kind;
        button->faceSize = choice;
      }
      metadata[i].hideLabel = customization.looks.get(lookKey).hidden;
      metadata[i].captionMode = customization.looks.mode(lookKey);
      metadata[i].manualSize = choice != AutoSize;
      metadata[i].preferred = sizeRatio(choice);
      metadata[i].scale =
          controlStyle(metadata[i].label, moduleStyleName(q->module->model),
                       appearance)
              .size;
      // Identity always uses the complete source label. Caption fitting below
      // may abbreviate it, but resizing must never choose a different skin.
      if (auto* knob = dynamic_cast<ParametricKnob*>(q))
        knob->setIdentity(metadata[i].label, moduleStyleName(q->module->model),
                          appearance, metadata[i].manualSize);
      if (auto* button = dynamic_cast<ExposedSwitch*>(q))
        button->setIdentity(metadata[i].label,
                            moduleStyleName(q->module->model), appearance,
                            darkPanel(), frame->faceColor);
    }
    if (auto font = computerscare::type::font()) {
      auto* vg = APP->window->vg;
      nvgSave(vg);
      nvgFontFaceId(vg, font->handle);
      nvgFontSize(vg, 14);
      for (auto& item : metadata) {
        std::string full = item.label;
        auto measure = [&](const std::string& word) {
          auto text = computerscare::type::alternates(
              labelCase(word, appearance.modules), appearance.modules);
          return nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, nullptr);
        };
        for (const auto& word : labelWords(full))
          if (measure(word) > contentWidth - (contentWidth < 210 ? 18 : 30)) {
            item.label = abbreviatedLabel(full);
            break;
          }
        for (const auto& word : labelWords(item.label))
          item.captionWidth = std::max(item.captionWidth, measure(word) + 6);
      }
      nvgRestore(vg);
    }
    float inset =
        region ? region->pos.x + 2 : (contentWidth < 210 ? 6.f : 10.f);
    float layoutWidth =
        contentWidth - (region ? 4.f : (contentWidth < 210 ? 14.f : 25.f));
    float available = std::max(0.f, bottom - top - 10);
    const bool ordered = arrangeByModule || customization.order.flatOrdered();
    auto identity = [&](int index) {
      auto* p = static_cast<app::ParamWidget*>(active[index]);
      return PanelKey(p->module->id, PanelKey::Param, p->paramId);
    };
    std::vector<std::pair<float, float>> hints;
    if (!ordered && !previousParamCenters.empty()) {
      for (int i = 0; i < int(active.size()); ++i) {
        auto it = previousParamCenters.find(identity(i));
        hints.push_back(it == previousParamCenters.end()
                            ? std::make_pair(-1.f, -1.f)
                            : it->second);
      }
    }
    auto& plan = geometry().nextParams();
    std::string signature =
        PanelGeometry::area(layoutWidth, available) + (ordered ? "o" : "a");
    for (size_t i = 0; i < active.size(); ++i) {
      auto k = identity(int(i));
      signature += ":" + std::to_string(memberOrdinal(k.module)) + "," +
                   std::to_string(k.index) + "," +
                   std::to_string(controlSize({k.module, 0, k.index}));
      if (metadata[i].hideLabel || metadata[i].captionMode)
        signature += "l" + std::to_string(metadata[i].captionMode) +
                     (metadata[i].hideLabel ? "h" : "v");
    }
    if (plan.key != signature || plan.cells.size() != active.size()) {
      plan.cells =
          layoutParams(metadata, layoutWidth, available, ordered, hints);
      plan.key = signature;
    }
    const auto& cells = plan.cells;
    if (!ordered && layoutWidth > 0 && available > 0) {
      previousParamCenters.clear();
      for (auto& c : cells)
        previousParamCenters[identity(c.index)] = {c.x / layoutWidth,
                                                   c.y / available};
    }
    if (region && !cells.empty()) {
      float firstControlTop = INFINITY;
      for (const auto& cell : cells)
        firstControlTop =
            std::min(firstControlTop, cell.y - cell.diameter * .5f);
      top -= std::max(0.f, firstControlTop);
    }
    if (!region)
      frame->box = Rect(Vec(6, top),
                        Vec(contentWidth - 12, std::max(0.f, bottom - top)));
    // The empty parameter area is still its own section. It must not make
    // the action strip grow to occupy the whole panel when nothing is mapped.
    if (!region) frame->visible = available > 0 && (!expanded || editPreview);
    // Fit captions to their available space independently of knob diameter.
    float paramLabelSize = customization.paramLabelSize;
    struct Caption {
      std::string text, sizingGroup;
      float left = INFINITY, right = -INFINITY, bottom = 0, row = -1,
            height = 0;
      int count = 0;
    };
    std::map<std::string, Caption> captions;
    const auto captionKeys = paramCaptionKeys(metadata, ordered);
    auto sourceCaptionKey = [&](const ParamCell& cell) {
      if (cell.block >= 0)
        return std::string("block:") + std::to_string(cell.block);
      return captionKeys[cell.index];
    };
    // Split captions within the canonical layout; names never enter geometry
    // planning or artwork identity. Different names share the existing space.
    auto displayName = [&](const ParamCell& cell) {
      auto* p = static_cast<app::ParamWidget*>(active[cell.index]);
      auto it = customization.labels.find({p->module->id, 0, p->paramId});
      return it == customization.labels.end() ? std::string() : it->second;
    };
    std::map<std::string, std::set<std::string>> variants;
    for (const auto& cell : cells)
      variants[sourceCaptionKey(cell)].insert(displayName(cell));
    auto compoundLabel = [&](const ParamCell& cell) {
      auto name = names.find(active[cell.index]);
      return name != names.end() && paramNumberCount(name->second.first) > 1;
    };
    auto splitCaption = [&](const ParamCell& cell) {
      return compoundLabel(cell) || variants[sourceCaptionKey(cell)].size() > 1;
    };
    std::map<int, std::string> splitKeys;
    std::string previousSource, previousName, runKey;
    float previousRow = -1;
    for (const auto& cell : cells) {
      auto source = sourceCaptionKey(cell);
      auto name = displayName(cell);
      if (source != previousSource || name != previousName ||
          cell.y != previousRow)
        runKey = source + ":caption:" + std::to_string(cell.index);
      splitKeys[cell.index] = runKey;
      previousSource = source;
      previousName = name;
      previousRow = cell.y;
    }
    auto captionKey = [&](const ParamCell& cell) {
      // Multiple numeric components belong to the label, not a one-dimensional
      // channel badge. Keep a separate caption inside the existing layout cell.
      if (compoundLabel(cell)) return "compound:" + std::to_string(cell.index);
      return splitCaption(cell) ? splitKeys.at(cell.index)
                                : sourceCaptionKey(cell);
    };
    std::map<std::string, std::string> displayCaptions;
    for (const auto& cell : cells) {
      auto name = displayName(cell);
      if (!name.empty()) displayCaptions[captionKey(cell)] = name;
    }
    std::map<std::string, std::vector<LabelKey>> captionTargets;
    std::map<std::string, int> captionCounts;
    std::map<std::string, std::map<int64_t, int>> captionModules,
        captionModuleCounts;
    std::map<std::pair<std::string, int64_t>, int> localOrdinals;
    std::map<std::string, bool> captionNeeded, captionHasKnob;
    std::map<std::string, float> buttonCaptionBottom;
    for (const auto& cell : cells) {
      auto key = captionKey(cell);
      ++captionCounts[key];
      auto* parameter = static_cast<app::ParamWidget*>(active[cell.index]);
      captionTargets[key].push_back(
          {parameter->module->id, 0, parameter->paramId});
      captionModules[key].emplace(parameter->module->id, 0);
      ++captionModuleCounts[key][parameter->module->id];
      auto* button = dynamic_cast<ExposedSwitch*>(active[cell.index]);
      int mode = metadata[cell.index].captionMode;
      if (button && (mode == Separate || mode == Plain))
        button->faceNumber = -1;
      captionNeeded[key] = captionNeeded[key] || mode || !button ||
                           button->faceKind != Generated ||
                           !button->momentary || button->faceNumber >= 0;
      captionHasKnob[key] = captionHasKnob[key] || !button;
    }
    // Namespace only shared captions with more than one source module.
    // Use the saved member order, independent of resize and exposure order.
    for (auto& entry : captionModules) {
      std::set<plugin::Model*> models;
      for (auto* item : active) {
        auto* parameter = static_cast<app::ParamWidget*>(item);
        if (entry.second.count(parameter->module->id))
          models.insert(parameter->module->model);
      }
      int ordinal = 0;
      for (const auto& member : members) {
        auto found = entry.second.find(member.id);
        auto* source = find(member.id);
        bool sameModel =
            models.size() == 1 && source && source->model == *models.begin();
        if (sameModel || found != entry.second.end()) ++ordinal;
        if (found != entry.second.end()) found->second = ordinal;
      }
      for (auto* item : active) {
        auto* parameter = static_cast<app::ParamWidget*>(item);
        auto found = entry.second.find(parameter->module->id);
        if (found != entry.second.end() && !found->second)
          found->second = ++ordinal;
      }
    }
    for (const auto& cell : cells) {
      auto* item = active[cell.index];
      auto* parameter = static_cast<app::ParamWidget*>(item);
      const auto& sources = captionModules.at(captionKey(cell));
      int moduleOrdinal =
          sources.size() > 1 ? sources.at(parameter->module->id) : 0;
      if (auto* knob = dynamic_cast<ParametricKnob*>(item)) {
        bool repeatedWithinModule = false;
        for (const auto& count : captionModuleCounts.at(captionKey(cell)))
          repeatedWithinModule |= count.second > 1;
        int localOrdinal =
            ++localOrdinals[{captionKey(cell), parameter->module->id}];
        int ordinal =
            !knob->numberedLabel
                ? (moduleOrdinal > 0 && !repeatedWithinModule ? moduleOrdinal
                                                              : localOrdinal)
                : 0;
        knob->setGroupedNumber(
            metadata[cell.index].captionMode != Plain &&
                captionCounts[captionKey(cell)] > 1,
            ordinal,
            (knob->numberedLabel || repeatedWithinModule) ? moduleOrdinal : 0);
      }
      if (auto* button = dynamic_cast<ExposedSwitch*>(item)) {
        auto mode = metadata[cell.index].captionMode;
        button->faceModuleOrdinal = mode == Plain ? 0 : moduleOrdinal;
        if (mode == Numbered && button->faceNumber < 0 &&
            captionCounts[captionKey(cell)] > 1 && !button->multipleOptions())
          button->faceNumber =
              ++localOrdinals[{captionKey(cell), parameter->module->id}];
      }
      if (auto* visual = dynamic_cast<ParamVisual*>(item))
        visual->setVisualSize(cell.diameter);
      Vec center(inset + cell.x, top + 5 + cell.y);
      item->box.pos = center - item->box.size * .5f;
      item->visible = true;
      if (auto* button = dynamic_cast<ExposedSwitch*>(item)) {
        float scale = cell.diameter / 25.f;
        for (auto* child : button->children)
          if (auto* face = dynamic_cast<ExposedSwitch::Face*>(child)) {
            auto shape = face->geometry(false);
            float edge = 0;
            for (auto point : shape.back) edge = std::max(edge, point.y);
            buttonCaptionBottom[captionKey(cell)] =
                std::max(buttonCaptionBottom[captionKey(cell)],
                         std::max(item->box.getBottom() + 1.f,
                                  item->box.pos.y +
                                      (face->box.pos.y + edge) * scale + 3.f));
          }
      }
    }
    size_t firstCaption = controlLabels.size();
    for (auto cell : cells) {
      auto key = captionKey(cell);
      bool split = splitCaption(cell);
      if (split) {
        cell.block = -1;
        cell.labelWidth = cell.diameter + 4.f;
        float space = bottom - (top + 5 + cell.y + cell.diameter * .5f);
        for (const auto& other : cells)
          if (other.y > cell.y && std::abs(other.x - cell.x) <
                                      (other.diameter + cell.diameter) * .5f)
            space = std::min(space, other.y - other.diameter * .5f - cell.y -
                                        cell.diameter * .5f);
        cell.labelHeight = std::max(8.f, space - 2.f);
        cell.fixedCaption = false;
      }
      if (metadata[cell.index].hideLabel || !captionNeeded[key] ||
          cell.labelWidth <= 0)
        continue;
      auto label = metadata[cell.index].label;
      auto* button = dynamic_cast<ExposedSwitch*>(active[cell.index]);
      bool numberedButton = button && button->faceNumber >= 0;
      const auto sizingGroup =
          std::string("param:") +
          (arrangeByModule ? std::to_string(static_cast<app::ParamWidget*>(
                                                active[cell.index])
                                                ->module->id) +
                                 ":"
                           : "") +
          paramFamily(metadata[cell.index].label);
      if (numberedButton ||
          (metadata[cell.index].captionMode == Plain && captionCounts[key] > 1))
        label = paramFamilyCaption(label);
      Vec center(inset + cell.x, top + 5 + cell.y);
      bool buttonsOnly = !captionHasKnob[key];
      if (cell.block >= 0) {
        controlLabels.push_back(
            {Vec(inset + cell.captionX, buttonsOnly ? buttonCaptionBottom[key]
                                                    : top + 5 + cell.captionY),
             cell.labelWidth,
             displayCaptions.count(key) ? displayCaptions.at(key)
             : numberedButton           ? paramFamilyCaption(cell.captionText)
                                        : cell.captionText,
             false, NVG_ALIGN_CENTER, paramLabelSize, cell.labelHeight, false,
             displayCaptions.count(key) != 0});
        controlLabels.back().sizingGroup = sizingGroup;
        controlLabels.back().targets = captionTargets.at(key);
        continue;
      }
      auto& caption = captions[key];
      caption.sizingGroup = sizingGroup;
      if (!caption.count)
        caption.text = label;
      else if (caption.text != label) {
        // The control face identifies each member of the shared caption.
        caption.text = paramFamilyCaption(caption.text);
      }
      // A family spanning rows has one caption under its final row. Bounds
      // from earlier rows must not cover a neighbour's caption on that row.
      if (caption.row != cell.y) {
        caption.left = INFINITY;
        caption.right = -INFINITY;
        caption.row = cell.y;
        caption.height = cell.labelHeight;
      }
      float half = cell.labelWidth * .5f;
      caption.left = std::min(caption.left, center.x - half);
      caption.right = std::max(caption.right, center.x + half);
      caption.bottom = std::max(
          caption.bottom, buttonsOnly         ? buttonCaptionBottom[key]
                          : cell.fixedCaption ? top + 5 + cell.captionY
                                              : center.y + cell.diameter * .5f +
                                                    (split ? 1.f : 5.f));
      ++caption.count;
    }
    for (const auto& entry : captions) {
      const auto& caption = entry.second;
      controlLabels.push_back(
          {Vec((caption.left + caption.right) * .5f, caption.bottom),
           caption.right - caption.left,
           displayCaptions.count(entry.first) ? displayCaptions.at(entry.first)
                                              : caption.text,
           false, NVG_ALIGN_CENTER, paramLabelSize, caption.height, false,
           displayCaptions.count(entry.first) != 0});
      controlLabels.back().sizingGroup = caption.sizingGroup;
      controlLabels.back().targets = captionTargets.at(entry.first);
    }
    // A switch can be shorter than its hit box. Keep captions between the
    // bottom of that box and the next row, even in the compact layout.
    for (size_t i = firstCaption; i < controlLabels.size(); ++i) {
      auto& l = controlLabels[i];
      Rect r = l.bounds();
      float end = std::min(bottom, r.getBottom());
      for (auto* item : active) {
        auto b = item->box;
        if (b.pos.y > r.pos.y && b.pos.x < r.getRight() &&
            b.getRight() > r.pos.x)
          end = std::min(end, b.pos.y - 1);
      }
      l.maxHeight = std::max(1.f, end - r.pos.y);
    }
  }
  void layoutPortBlock(const std::vector<widget::Widget*>& items,
                       phlooper::WarpedBlock* block, Rect region) {
    block->visible = !items.empty() && (!expanded || editPreview);
    block->box = region;
  }
  void layoutPortControls(
      const std::vector<widget::Widget*>& items, phlooper::WarpedBlock* block,
      int columns, bool output,
      const std::map<widget::Widget*, std::pair<std::string, std::string>>&
          names,
      bool allowLarge) {
    if (items.empty()) return;
    // The frames expand into the gaps in finishFrames(). Center the full
    // jack/caption group within that final face, not the old grid.
    Rect region = frameContent(block);
    columns = std::max(1, columns);
    int rows = layoutRows(items.size(), columns);
    float cellW = region.size.x / columns;
    float cellH = region.size.y / rows;
    auto& plan = geometry().nextPorts();
    auto signature = PanelGeometry::area(region.size.x, region.size.y) +
                     (output ? "o" : "i");
    std::set<widget::Widget*> hiddenPorts;
    for (auto* item : items)
      for (const auto& p : ports)
        if (p.face == item) {
          if (customization.looks.get({p.id, p.input ? 1 : 2, p.portId})
                  .hidden) {
            hiddenPorts.insert(item);
            signature += "h";
          }
          signature += ":" + std::to_string(memberOrdinal(p.id)) + "," +
                       std::to_string(p.portId);
        }
    bool reuse = plan.key == signature && plan.cells.size() == items.size();
    if (!reuse) {
      plan.key = signature;
      plan.cells.clear();
    }
    for (size_t i = 0; i < items.size(); ++i) {
      auto* face = static_cast<PortFace*>(items[i]);
      int rowCount =
          std::min(columns, int(items.size()) - int(i / columns) * columns);
      Vec origin = region.pos + Vec((columns - rowCount) * cellW * .5f +
                                        (i % columns) * cellW,
                                    (i / columns) * cellH);
      if (!reuse) {
        auto cell = planPortCell(cellW, cellH, !output, allowLarge);
        if (hiddenPorts.count(face)) {
          cell.label.h = 0;
          cell.jack.y = (cellH - cell.jack.h) * .5f;
        }
        for (auto* rect : {&cell.jack, &cell.label}) {
          rect->x += origin.x - region.pos.x;
          rect->y += origin.y - region.pos.y;
        }
        plan.cells.push_back(cell);
      }
      const auto& cell = plan.cells[i];
      face->compact = !cell.large;
      face->box = Rect(region.pos + Vec(cell.jack.x, cell.jack.y),
                       Vec(cell.jack.w, cell.jack.h));
      face->visible = true;
      auto found = names.find(face);
      if (found != names.end() && cell.label.h > 0) {
        controlLabels.push_back(
            {region.pos + Vec(cell.label.x + cell.label.w * .5f, cell.label.y),
             cell.label.w, portCaption(face, found->second.first), output,
             NVG_ALIGN_CENTER, float(customization.paramLabelSize),
             cell.label.h, true, hasCustomPortLabel(face)});
        for (const auto& p : ports)
          if (p.face == face)
            controlLabels.back().targets.push_back(
                {p.id, p.input ? 1 : 2, p.portId});
      }
    }
  }
  struct PortBlockLayout {
    std::vector<widget::Widget*> items;
    phlooper::WarpedBlock* block;
    int columns;
    bool output;
  };
  void layoutPanelPorts(
      const std::vector<PortBlockLayout>& blocks,
      const std::map<widget::Widget*, std::pair<std::string, std::string>>&
          names) {
    // Choose once for the entire panel, including separate module tiles.
    bool allowLarge = true;
    for (const auto& b : blocks) {
      if (b.items.empty()) continue;
      auto region = frameContent(b.block);
      int columns = std::max(1, b.columns);
      allowLarge &=
          planPortCell(region.size.x / columns,
                       region.size.y / layoutRows(b.items.size(), columns),
                       !b.output)
              .large;
    }
    for (const auto& b : blocks)
      layoutPortControls(b.items, b.block, b.columns, b.output, names,
                         allowLarge);
  }
  void layoutOnlyJacks(
      std::vector<widget::Widget*> inputs, std::vector<widget::Widget*> outputs,
      const std::vector<widget::Widget*>& knobs,
      const std::map<widget::Widget*, std::pair<std::string, std::string>>&
          names) {
    jacksOnly = true;
    getParam(Module::WIGGLE_AMOUNT)->visible = false;
    for (auto& parameter : parameters) parameter.knob->visible = false;
    float minimum =
        minimumJackWidth(inputs.size() + 6, outputs.size(), knobs.size(),
                         module ? members.size() : browserMemberCount,
                         controlsHidden, sequence.steps.size());
    float width = std::max(minimum, std::ceil(requestedWidth / 15) * 15);
    bool changed = box.size.x != width;
    box.size.x = width;
    lastLayoutWidth = width;
    if (auto* m = getModule<Module>()) m->panelWidth.store(requestedWidth);
    leftHandle->minWidth = rightHandle->minWidth = minimum;
    rightHandle->box.pos.x = width - rightHandle->box.size.x;
    controlLabels.clear();
    headings.clear();
    frame->visible = false;
    titleFrame->visible = true;
    layoutTier = 0;
    responsive = ResponsiveLayout();
    responsive.width = width;
    float ownTop = layoutHeaderControls(width) + 4;
    layoutOwnControls(width, ownTop);
    auto plan = compactPanelLayout(width, 368 - ownFrame->box.getBottom(),
                                   knobs.size(), inputs.size(), outputs.size());
    int inputCols = plan.inputColumns, outputCols = plan.outputColumns;
    bool beside = plan.beside;
    float inputWidth = plan.inputWidth, outputWidth = plan.outputWidth;
    float inputHeight = plan.inputHeight, outputHeight = plan.outputHeight;
    float y = 368 - plan.portHeight;
    float parameterTop = ownFrame->box.getBottom() + 8;
    float parameterBottom = y - 8;
    layoutPortBlock(inputs, inputFrame,
                    Rect(Vec(6, y), Vec(inputWidth, inputHeight)));
    if (!beside && !inputs.empty()) y += inputHeight + 8;
    layoutPortBlock(outputs, outputFrame,
                    Rect(Vec(beside ? width - 6 - outputWidth : 6, y),
                         Vec(outputWidth, outputHeight)));
    outputFrame->visible = !outputs.empty() && (!expanded || editPreview);
    layoutMappedParameters(knobs, names, parameterTop, parameterBottom);
    finishFrames();
    layoutPanelPorts({{inputs, inputFrame, inputCols, false},
                      {outputs, outputFrame, outputCols, true}},
                     names);
    if (changed && !resizingPanel && !ejecting && !editSession &&
        parent == homeRack->getModuleContainer())
      homeRack->setModulePosForce(this, box.pos);
  }
#include "Beekapoo/panel/BeekapooArrange.hpp"
#include "Beekapoo/panel/BeekapooModeHeader.hpp"
#include "Beekapoo/panel/BeekapooPanelGroups.hpp"
  void finishPanelResize();
  void restoreRegenerationView(Vec panelPosition, Vec offset, float zoom);
  void resizePanel(Rect proposed, bool right) {
    const Rect previous = box;
    const float previousRequested = requestedWidth;
    resizingPanel = true;
    box = proposed;
    requestedWidth = proposed.size.x;
    // Resolve responsive minimum widths before checking the occupied space.
    layoutControls();
    if (!right) box.pos.x = proposed.getRight() - box.size.x;
    if (parent == homeRack->getModuleContainer() &&
        !homeRack->requestModulePos(this, box.pos)) {
      box = previous;
      requestedWidth = previousRequested;
      layoutControls();
      box.pos = previous.pos;
    }
    resizingPanel = false;
    if (box.pos != previous.pos || box.size != previous.size)
      finishPanelResize();
  }
  void layoutControls() {
    auto& current = geometry();
    current.begin();
    DEFER({ current.finish(); });
    auto* state = getModule<Module>();
    cancelPanelDrag();
    arrangeSlots.clear();
    if (!state || members.empty()) arranging = false;
    controlsHidden = state && state->hideControls.load();
    presentationReady = inputTopologyReady = false;
    for (auto* frames :
         {&memberFrames, &memberInputFrames, &memberOutputFrames})
      for (auto* block : *frames) block->visible = false;
    for (auto& regions : groupedSections) regions.clear();
    hoveredGroupRegion = Rect();
    hoveredGroupMember = -1;
    refreshAppearance();
    // Editing reveals the originals without blanking the owner's live panel.
    editPreview = bool(editSession);
    controls->visible = !expanded || editPreview;
    std::vector<widget::Widget*> items[3];
    for (auto& p : parameters) p.knob->visible = true;
    for (auto& p : ports) {
      p.face->visible = findPort(p);
    }
    std::map<widget::Widget*, std::pair<std::string, std::string>> names;
    std::vector<const Member*> ordered;
    for (const auto& m : members) ordered.push_back(&m);
    std::sort(
        ordered.begin(), ordered.end(), [](const Member* a, const Member* b) {
          return a->position.y == b->position.y ? a->position.x < b->position.x
                                                : a->position.y < b->position.y;
        });
    for (auto* m : ordered) {
      std::vector<const Parameter*> params;
      std::vector<const Port*> jacks;
      for (const auto& p : parameters)
        if (p.id == m->id) params.push_back(&p);
      for (const auto& p : ports)
        if (p.id == m->id && findPort(p)) jacks.push_back(&p);
      std::sort(params.begin(), params.end(),
                [](const Parameter* a, const Parameter* b) {
                  return a->paramId < b->paramId;
                });
      std::sort(jacks.begin(), jacks.end(), [](const Port* a, const Port* b) {
        return a->portId < b->portId;
      });
      for (auto* p : params)
        if (auto* w = find(p->id))
          if (auto* q = w->module->getParamQuantity(p->paramId)) {
            items[0].push_back(p->knob);
            names[p->knob] = {q->getLabel(), memberName(p->id)};
          }
      for (auto* p : jacks) {
        items[p->input ? 1 : 2].push_back(p->face);
        auto* source = originalPort(*p);
        auto* info = source ? source->getPortInfo() : nullptr;
        names[p->face] = {p->shared.label.empty()
                              ? (info ? info->getName() : "Port")
                              : p->shared.label,
                          memberName(p->id)};
      }
    }
    std::map<widget::Widget*, PanelKey> keys;
    {
      for (auto& p : parameters)
        keys[p.knob] = PanelKey(
            p.id, arrangeByModule ? PanelKey::Param : PanelKey::CommonParam,
            p.paramId);
      for (auto& p : ports)
        keys[p.face] = PanelKey(
            p.id,
            groupPortsByModule
                ? (p.input ? PanelKey::Input : PanelKey::Output)
                : (p.input ? PanelKey::CommonInput : PanelKey::CommonOutput),
            p.portId, p.shared.key);
      for (auto& list : items)
        if (!customization.custom.active || &list != &items[0])
          customization.order.orderAndAppend(
              list, [&](widget::Widget* item) { return keys.at(item); });
    }
    DEFER({
      if (arranging) {
        if (!arrangeByModule && !customization.order.flatOrdered()) {
          // Capture the actual automatic layout on the first drag.
          auto& knobs = items[0];
          std::stable_sort(knobs.begin(), knobs.end(),
                           [](widget::Widget* a, widget::Widget* b) {
                             return a->box.getCenter().y < b->box.getCenter().y;
                           });
          for (auto first = knobs.begin(); first != knobs.end();) {
            auto end = first + 1;
            while (end != knobs.end() &&
                   (*end)->box.getCenter().y - (*first)->box.getCenter().y <
                       (*first)->box.size.y * .5f)
              ++end;
            std::stable_sort(
                first, end, [](widget::Widget* a, widget::Widget* b) {
                  return a->box.getCenter().x < b->box.getCenter().x;
                });
            first = end;
          }
        }
        for (auto& region : groupedSections[0])
          arrangeSlots.push_back({PanelKey(region.memberId, PanelKey::Block),
                                  region.block, nullptr});
        for (auto& list : items)
          for (auto* item : list)
            if (item->visible)
              arrangeSlots.push_back({keys.at(item), item->box, item});
        linkArrangeCaptions();
      }
    });
    if (arrangeByModule &&
        (!items[0].empty() ||
         (customization.custom.active &&
          std::any_of(
              customization.custom.blocks.begin(),
              customization.custom.blocks.end(),
              [](const CustomLayout::Block& b) { return b.placeholder; })) ||
         (groupPortsByModule && (!items[1].empty() || !items[2].empty())))) {
      layoutGroupedControls(items[0], items[1], items[2], names);
      applyBlockColors();
      return;
    }
    if (requestedWidth < 210 ||
        minimumLayoutWidth(items[0].size(), items[1].size(), items[2].size()) >
            requestedWidth) {
      layoutOnlyJacks(items[1], items[2], items[0], names);
      return;
    }
    jacksOnly = false;
    titleFrame->visible = true;
    ownFrame->visible = true;
    for (auto* button : managementButtons) button->visible = true;

    if (state) state->panelWidth.store(requestedWidth);
    responsive = responsiveLayout(requestedWidth, items[0].size(),
                                  items[1].size(), items[2].size());
    float width = responsive.width;
    layoutTier = responsive.tier;
    bool changed = box.size.x != width;
    box.size.x = width;
    lastLayoutWidth = width;
    float minimumWidth =
        minimumJackWidth(items[1].size() + 6, items[2].size(), items[0].size(),
                         members.size(), controlsHidden, sequence.steps.size());
    if (leftHandle) leftHandle->minWidth = minimumWidth;
    if (rightHandle) {
      rightHandle->minWidth = minimumWidth;
      rightHandle->box.pos.x = width - rightHandle->box.size.x;
    }
    controlLabels.clear();
    headings.clear();
    float ownTop = layoutHeaderControls(width) + 4;
    float ownHeight = layoutOwnControls(width, ownTop);
    responsive.paramTop = ownTop + ownHeight + 8;
    float py = responsive.paramTop;
    frame->box = Rect(Vec(responsive.paramLeft, py),
                      Vec(responsive.paramWidth, responsive.paramHeight));
    frame->visible = responsive.paramHeight > 0 && (!expanded || editPreview);
    auto portsPlan =
        compactPanelLayout(width, 368 - ownFrame->box.getBottom(),
                           items[0].size(), items[1].size(), items[2].size());
    if (!portsPlan.fits) {
      layoutOnlyJacks(items[1], items[2], items[0], names);
      return;
    }
    responsive.inputColumns = portsPlan.inputColumns;
    responsive.outputColumns = portsPlan.outputColumns;
    responsive.portHeight = portsPlan.portHeight;
    float portY = 368 - portsPlan.portHeight;
    layoutPortBlock(
        items[1], inputFrame,
        Rect(Vec(6, portY), Vec(portsPlan.inputWidth, portsPlan.inputHeight)));
    float outY = portY + (!portsPlan.beside && !items[1].empty()
                              ? portsPlan.inputHeight + 8
                              : 0);
    layoutPortBlock(
        items[2], outputFrame,
        Rect(
            Vec(portsPlan.beside ? width - 6 - portsPlan.outputWidth : 6, outY),
            Vec(portsPlan.outputWidth, portsPlan.outputHeight)));
    outputFrame->visible = !items[2].empty() && (!expanded || editPreview);
    layoutMappedParameters(items[0], names, responsive.paramTop, portY - 8);
    finishFrames();
    layoutPanelPorts({{items[1], inputFrame, responsive.inputColumns, false},
                      {items[2], outputFrame, responsive.outputColumns, true}},
                     names);
    if (changed && !resizingPanel && !ejecting && !editSession &&
        parent == homeRack->getModuleContainer())
      homeRack->setModulePosForce(this, box.pos);
  }
  void exposeParameter(int64_t id, int index) {
    for (const auto& p : parameters)
      if (p.id == id && p.paramId == index) return;
    auto* w = find(id);
    if (!w || index < 0 || index >= int(w->module->params.size())) return;
    auto* q = w->module->getParamQuantity(index);
    if (!q) return;
    auto* source = w->getParam(index);
    auto* sourceSwitch = dynamic_cast<app::Switch*>(source);
    bool discrete = dynamic_cast<engine::SwitchQuantity*>(q) || q->snapEnabled;
    app::ParamWidget* knob;
    if (sourceSwitch || (dynamic_cast<engine::SwitchQuantity*>(q) &&
                         !dynamic_cast<app::Knob*>(source))) {
      auto* button = createParamCentered<MappedParam<ExposedSwitch>>(
          Vec(), w->module, index);
      button->source = source;
      button->momentary = sourceSwitch && sourceSwitch->momentary;
      knob = button;
    } else {
      auto* generated = new MappedParam<ParametricKnob>;
      generated->module = w->module;
      generated->paramId = index;
      generated->snap = discrete;
      generated->initParamQuantity();
      generated->setIdentity(q->getLabel(), moduleStyleName(w->model),
                             appearance);
      knob = generated;
    }
    auto caption = [this, id, index] {
      auto* w = find(id);
      auto* q = w ? w->module->getParamQuantity(index) : nullptr;
      std::string text =
          memberName(id) + "\n" +
          (q ? q->getLabel() + ": " + q->getDisplayValueString() + q->getUnit()
             : "");
      if (APP->engine->getParamHandle(id, index))
        text += "\nMIDI mapped: step recall skipped";
      return text;
    };
    auto menu = [this, id, index](ui::Menu* menu) {
      appendLabelMenu(menu, {id, 0, index}, true);
    };
    if (auto* mapped = dynamic_cast<MappedParam<ExposedSwitch>*>(knob)) {
      mapped->caption = caption;
      mapped->extendMenu = menu;
      mapped->customCaption = [this, id, index] {
        return controlLabel({id, 0, index}, sourceLabel({id, 0, index}));
      };
    }
    if (auto* mapped = dynamic_cast<MappedParam<ParametricKnob>*>(knob)) {
      mapped->caption = caption;
      mapped->extendMenu = menu;
    }
    controls->addChild(knob);
    parameters.push_back({id, index, knob});
    layoutControls();
    saveGroup();
  }
  int sequenceRestoreDepth = 0;
  void restore(json_t* root) {
    auto* restoring = getModule<Module>();
    DEFER({ restoring->restoreAsPreset = false; });
    restoring->restoringSequence.store(true, std::memory_order_release);
    ++sequenceRestoreDepth;
    DEFER({
      if (--sequenceRestoreDepth == 0) {
        restoring->resetSequenceTransport.store(true);
        restoring->restoringSequence.store(false, std::memory_order_release);
      }
    });
    namedTopologyReady = false;
    DEFER({ resetNameTopology(); });
    arrangeByModule = json_is_true(json_object_get(root, "arrangeByModule"));
    groupPortsByModule = arrangeByModule && json_is_true(json_object_get(
                                                root, "groupPortsByModule"));
    if (incomingGroupPreset(module->id, root)) {
      importContents(root);
      return;
    }
    // Native duplicate/preset operations don't remap embedded module IDs.
    // Refuse a copied container's references instead of stealing its group.
    auto* owner = json_object_get(root, "owner");
    if (!json_is_integer(owner) || json_integer_value(owner) != module->id) {
      if (json_object_get(root, "contents"))
        importContents(root);
      else
        endAbstraction();
      return;
    }
    captureNewModules =
        !json_is_false(json_object_get(root, "captureNewModules"));
    hasEditPlacement = json_is_true(json_object_get(root, "hasEditPlacement"));
    markMembers = !json_is_false(json_object_get(root, "markMembers"));
    auto* list = json_object_get(root, "members");
    if (!json_is_array(list)) return;
    if (json_array_size(list) == 0) {
      endAbstraction();
      customization.looks.read(root);
      generation =
          GenerationRecord::fromJson(json_object_get(root, "generation"));
      if (auto* editing = json_object_get(root, "editing")) {
        if (json_is_object(editing)) {
          expanded = true;
          resumeEditSession(editing);
        }
      }
      saveGroup();
      return;
    }
    endAbstraction();
    sequence.steps.clear();
    generation =
        GenerationRecord::fromJson(json_object_get(root, "generation"));
    customization.read(root);
    // Individual controls lay out during restore. Apply saved bounds only
    // once the complete set of exposed controls is available.
    auto savedBounds = std::move(customization.custom.bounds);
    if (customization.custom.active) {
      arrangeByModule = true;
      groupPortsByModule = false;
    }
    {
      auto& target = randomLocks;
      auto* locks = json_object_get(root, "randomLocks");
      for (size_t i = 0; i < json_array_size(locks); ++i) {
        auto* lock = json_array_get(locks, i);
        auto* id = json_object_get(lock, "module");
        auto* param = json_object_get(lock, "param");
        if (json_is_integer(id) && json_is_integer(param) &&
            json_integer_value(param) >= -1 &&
            json_integer_value(param) <= INT_MAX)
          target.insert(
              {json_integer_value(id), int(json_integer_value(param))});
      }
    }
    panelCableIds.clear();
    auto* panelCables = json_object_get(root, "panelCables");
    for (size_t n = 0; n < json_array_size(panelCables); ++n)
      panelCableIds.insert(json_integer_value(json_array_get(panelCables, n)));
    routedCableIds.clear();
    auto* routed = json_object_get(root, "routedCables");
    for (size_t n = 0; n < json_array_size(routed); ++n)
      routedCableIds.insert(json_integer_value(json_array_get(routed, n)));
    internalCableIds.clear();
    auto* internalCables = json_object_get(root, "internalCables");
    for (size_t n = 0; n < json_array_size(internalCables); ++n)
      internalCableIds.insert(
          json_integer_value(json_array_get(internalCables, n)));
    bool complete = true;
    std::set<int64_t> seen;
    for (size_t i = 0; i < json_array_size(list); ++i) {
      auto* item = json_array_get(list, i);
      auto* idJ = json_object_get(item, "id");
      int64_t id = json_integer_value(idJ);
      // Earlier versions could admit the same grown module twice during Edit.
      if (json_is_integer(idJ) && seen.count(id)) continue;
      auto* registered = homeRack->getModule(id);
      auto* holder = dynamic_cast<Holder*>(registered);
      auto* w = holder ? holder->original : registered;
      double x = json_number_value(json_object_get(item, "x"));
      double y = json_number_value(json_object_get(item, "y"));
      if (!json_is_integer(idJ) || !w || w == this ||
          dynamic_cast<Beekapoo*>(w) ||
          (!w->visible && (!holder || ownedElsewhere(w->module))) ||
          !std::isfinite(x) || !std::isfinite(y)) {
        complete = false;
        continue;
      }
      seen.insert(id);
      members.push_back({id, Vec(x, y), w, holder});
    }
    if (!complete) {
      endAbstraction();
      status = "Group incomplete — available modules expanded";
      return;
    }
    auto* savedPositions = json_object_get(root, "subpatchPositions");
    for (size_t n = 0; n < json_array_size(savedPositions); ++n) {
      auto* p = json_array_get(savedPositions, n);
      int64_t id = json_integer_value(json_object_get(p, "id"));
      Vec pos(json_number_value(json_object_get(p, "x")),
              json_number_value(json_object_get(p, "y")));
      if (contains(APP->engine->getModule(id)) && pos.isFinite() &&
          pos.x >= 0 && pos.y >= 0)
        subpatchPositions[id] = pos;
    }
    auto* savedPorts = json_object_get(root, "ports");
    for (size_t i = 0; i < json_array_size(savedPorts); ++i) {
      auto* item = json_array_get(savedPorts, i);
      int64_t id = json_integer_value(json_object_get(item, "module"));
      int index = json_integer_value(json_object_get(item, "port"));
      bool input = json_is_true(json_object_get(item, "input"));
      if (!contains(APP->engine->getModule(id))) continue;
      auto* w = find(id);
      if (!w || index < 0) continue;
      auto* port = input ? w->getInput(index) : w->getOutput(index);
      if (port) {
        auto* route = json_object_get(item, "route");
        auto* bridge = json_object_get(item, "bridge");
        SharedInput shared;
        if (auto* key = json_object_get(item, "shared")) {
          shared.key = json_integer_value(key);
          if (auto* label = json_string_value(json_object_get(item, "label")))
            shared.label = label;
          auto* targets = json_object_get(item, "targets");
          for (size_t j = 0; j < json_array_size(targets); ++j) {
            auto* to = json_array_get(targets, j);
            int64_t child = json_integer_value(json_object_get(to, "module"));
            int input = json_integer_value(json_object_get(to, "port"));
            if (contains(APP->engine->getModule(child)) &&
                find(child)->getInput(input))
              shared.extra.push_back(
                  {child, input,
                   json_integer_value(json_object_get(to, "bridge"))});
          }
          auto* incoming = json_object_get(item, "incoming");
          for (size_t j = 0; j < json_array_size(incoming); ++j)
            shared.incoming.insert(
                json_integer_value(json_array_get(incoming, j)));
        }
        expose(w, port, json_is_integer(route) ? json_integer_value(route) : -1,
               json_is_integer(bridge) ? json_integer_value(bridge) : -1,
               shared);
      }
    }
    auto restoreParam = [&](json_t* param) {
      int64_t id = json_integer_value(json_object_get(param, "module"));
      if (contains(APP->engine->getModule(id)))
        exposeParameter(id,
                        json_integer_value(json_object_get(param, "param")));
    };
    auto* savedParams = json_object_get(root, "parameters");
    if (json_is_array(savedParams)) {
      for (size_t n = 0; n < json_array_size(savedParams); ++n)
        restoreParam(json_array_get(savedParams, n));
    }
    loadSequence(json_object_get(root, "sequence"));
    pack();
    customization.custom.bounds = std::move(savedBounds);
    layouts = readLayouts(root);
    previousParamCenters.clear();
    previousModuleFaces = {};
    layoutControls();
    if (json_is_true(json_object_get(root, "expanded"))) revealMembers(false);
    saveGroup();
    status = expanded ? "Modules expanded — abstraction retained"
                      : std::to_string(members.size()) +
                            " modules running behind this panel";
    if (expanded && json_is_object(json_object_get(root, "editing")))
      resumeEditSession(json_object_get(root, "editing"));
  }
  app::PortWidget* originalPort(const Port& p) {
    auto* w = find(p.id);
    return w ? (p.input ? w->getInput(p.portId) : w->getOutput(p.portId))
             : nullptr;
  }
  app::PortWidget* findPort(const Port& p) {
    return p.route >= 0 ? getInput(Module::inputBase + p.route)
                        : originalPort(p);
  }
  bool contains(engine::Module* m) const {
    for (const auto& member : members)
      if (m && member.id == m->id) return true;
    return false;
  }
  void showPlugs(app::CableWidget* cable, bool visible) {
    // Cache weak references to Rack's own plugs. Rediscover only when a cable
    // or plug is recreated, rather than scanning the widget tree every frame.
    auto& plugs = plugWidgets[cable->cable->id];
    if (!plugs.input || !plugs.output ||
        static_cast<void*>(plugs.input.get()) != cable->inputPlug ||
        static_cast<void*>(plugs.output.get()) != cable->outputPlug) {
      plugs = {};
      for (auto* container : homeRack->children)
        for (auto* child : container->children) {
          if (static_cast<void*>(child) == cable->inputPlug)
            plugs.input = child;
          if (static_cast<void*>(child) == cable->outputPlug)
            plugs.output = child;
        }
    }
    if (plugs.input) plugs.input->visible = visible;
    if (plugs.output) plugs.output->visible = visible;
  }
  void revealMembers(bool together, bool selectMembers = false) {
    if (members.empty()) return;
    closeView();
    auto* rack = homeRack;
    for (const auto& p : ports)
      if (auto* source = originalPort(p)) source->box.pos = p.originalPosition;
    std::vector<Member*> ordered;
    for (auto& member : members)
      if (find(member.id)) ordered.push_back(&member);
    std::sort(ordered.begin(), ordered.end(), [](Member* a, Member* b) {
      return a->position.y == b->position.y ? a->position.x < b->position.x
                                            : a->position.y < b->position.y;
    });
    Vec minimum(INFINITY, INFINITY), maximum(-INFINITY, -INFINITY);
    for (auto* member : ordered) {
      minimum.x = std::min(minimum.x, member->position.x);
      minimum.y = std::min(minimum.y, member->position.y);
      maximum.x =
          std::max(maximum.x, member->position.x + member->widget->box.size.x);
      maximum.y =
          std::max(maximum.y, member->position.y + member->widget->box.size.y);
    }
    Vec cursor(std::ceil(box.getRight() / RACK_GRID_WIDTH) * RACK_GRID_WIDTH,
               box.pos.y);
    if (together) {
      bool blocked;
      do {
        blocked = false;
        Rect candidate(cursor, maximum - minimum);
        for (auto* w : rack->getModules())
          if (w->visible && !contains(w->module) &&
              candidate.intersects(w->box)) {
            cursor.x = std::ceil(w->box.getRight() / RACK_GRID_WIDTH) *
                       RACK_GRID_WIDTH;
            blocked = true;
            break;
          }
      } while (blocked);
    }
    // Restoration and membership transitions temporarily reveal originals.
    // They must not turn that implementation step into a user selection.
    if (selectMembers) rack->deselectAll();
    for (auto* member : ordered) {
      auto* w = member->widget.get();
      auto* registered =
          member->holder ? static_cast<app::ModuleWidget*>(member->holder.get())
                         : w;
      w->visible = true;
      registered->visible = true;
      registered->box.size = w->box.size;
      registered->box.pos =
          together ? cursor + member->position - minimum : member->position;
      member->position = registered->box.pos;
      if (selectMembers) rack->select(registered, true);
    }
    expanded = true;
    syncInputCables(true);
    controls->visible = false;
    reconcileCablePresentation();
    if (!ordered.empty()) {
      auto* w = rack->getModule(ordered.front()->id);
      rack->requestModulePos(w, w->box.pos);
    }
    status = "Modules expanded — abstraction retained";
    saveGroup();
  }
  void expand() {
    if (!expanded) revealMembers(true, true);
  }
  void endAbstraction() {
    generation = {};
    closeView();
    if (!APP || !APP->scene) return;
    if (!expanded && !members.empty()) revealMembers(true);
    for (auto& p : ports) detachInput(p);
    ports.clear();
    members.clear();
    randomLocks.clear();
    customization = PanelCustomization{};
    layouts = {};
    subpatchPositions.clear();
    panelCableIds.clear();
    routedCableIds.clear();
    knownCableIds.clear();
    internalCableIds.clear();
    plugWidgets.clear();
    controls->clearChildren();
    parameters.clear();
    expanded = false;
    controls->visible = true;
    layoutControls();
    saveGroup();
    status = "Abstraction ended — modules remain in rack";
  }
  void expose(app::ModuleWidget* w, app::PortWidget* source, int route,
              int64_t bridge, const SharedInput& shared) {
    for (const auto& p : ports)
      if (shared.key >= 0 ? p.shared.key == shared.key
                          : (p.id == w->module->id &&
                             p.input == (source->type == engine::Port::INPUT) &&
                             p.portId == source->portId && p.shared.key < 0))
        return;
    // Let the original panel establish its own layout before we relocate any
    // native endpoint. Panels such as Voly Pector cache child positions on
    // their first step; caching our collapsed coordinates creates ghost jacks
    // when those originals are shown again.
    bool first = true;
    for (const auto& p : ports)
      if (p.id == w->module->id) first = false;
    if (first) {
      const auto type = source->type;
      const int index = source->portId;
      w->step();
      source = type == engine::Port::INPUT ? w->getInput(index)
                                           : w->getOutput(index);
      if (!source) return;
    }
    auto* face = new PortFace;
    face->source = source;
    face->input = source->type == engine::Port::INPUT;
    face->patched = [this](app::CableWidget* cable) {
      panelCableIds.insert(cable->cable->id);
      if (inputRoute(cable->cable)) routedCableIds.insert(cable->cable->id);
      knownCableIds.insert(cable->cable->id);
      cable->visible = true;
      showPlugs(cable, true);
      saveGroup();
    };
    face->box.size = face->artwork()->box.size;
    int64_t id = w->module->id;
    LabelKey labelKey{id, face->input ? 1 : 2, source->portId};
    face->extendMenu = [this, labelKey](ui::Menu* menu) {
      appendLabelMenu(menu, labelKey);
    };
    face->caption = [this, face, id, labelKey] {
      for (const auto& p : ports)
        if (p.face == face && p.shared.key >= 0) {
          std::set<int64_t> seen{p.id};
          std::string names = memberName(p.id);
          for (const auto& to : p.shared.extra)
            if (seen.insert(to.id).second) names += ", " + memberName(to.id);
          return names + "\n" + controlLabel(labelKey, p.shared.label);
        }
      auto* source = face->source.get();
      auto* info = source ? source->getPortInfo() : nullptr;
      return memberName(id) + "\n" +
             controlLabel(labelKey, info ? info->getName() : "Port");
    };
    controls->addChild(face);
    ports.push_back({w->module->id, source->portId,
                     source->type == engine::Port::INPUT, source->box.pos,
                     face});
    ports.back().shared = shared;
    if (face->input) attachInput(ports.back(), route, bridge);
    layoutControls();
    saveGroup();
  }
  void expose(app::ModuleWidget* w, app::PortWidget* source, int route = -1,
              int64_t bridge = -1) {
    expose(w, source, route, bridge, SharedInput{});
  }
  bool boundaryPort(app::PortWidget* port) const {
    ScopedSubviewRack mainScope(homeRack);
    for (const auto& p : ports)
      if (p.route >= 0 && p.id == port->module->id &&
          p.portId == port->portId && port->type == engine::Port::INPUT) {
        auto* proxy =
            const_cast<Beekapoo*>(this)->getInput(Module::inputBase + p.route);
        for (auto* cable : homeRack->getCompleteCables())
          if (cable->cable->inputModule == module &&
              cable->cable->inputId == proxy->portId &&
              !contains(cable->cable->outputModule))
            return true;
      }
    for (auto* cable : homeRack->getCompleteCables())
      if (!inputBridge(cable->cable) &&
          (cable->inputPort == port || cable->outputPort == port) &&
          contains(cable->cable->inputModule) !=
              contains(cable->cable->outputModule))
        return true;
    return false;
  }
  bool exposed(app::PortWidget* port) const {
    if (!port || !port->module) return false;
    for (const auto& p : ports)
      if (p.targets(port->module->id, port->portId) &&
          p.input == (port->type == engine::Port::INPUT))
        return true;
    return false;
  }
  bool exposed(app::ParamWidget* param) const {
    if (!param || !param->module) return false;
    for (const auto& p : parameters)
      if (p.id == param->module->id && p.paramId == param->paramId) return true;
    return false;
  }
  void togglePort(app::PortWidget* source) {
    if (!source || !source->module || boundaryPort(source)) return;
    for (const auto& p : ports)
      if (p.input && p.shared.key >= 0 &&
          p.targets(source->module->id, source->portId) &&
          !homeRack->getCompleteCablesOnPort(findPort(p)).empty())
        return;
    auto* action = beginAction("change exposed port");
    for (auto it = ports.begin(); it != ports.end(); ++it)
      if (it->input == (source->type == engine::Port::INPUT) &&
          it->targets(source->module->id, source->portId)) {
        source->box.pos = it->originalPosition;
        detachInput(*it);
        controls->removeChild(it->face);
        delete it->face;
        ports.erase(it);
        layoutControls();
        saveGroup();
        finishAction(action);
        return;
      }
    expose(find(source->module->id), source);
    finishAction(action);
  }
  void toggleParameter(app::ParamWidget* source) {
    if (!source || !source->module) return;
    auto* action = beginAction("change exposed parameter");
    for (auto it = parameters.begin(); it != parameters.end(); ++it)
      if (it->id == source->module->id && it->paramId == source->paramId) {
        controls->removeChild(it->knob);
        delete it->knob;
        parameters.erase(it);
        layoutControls();
        saveGroup();
        finishAction(action);
        return;
      }
    exposeParameter(source->module->id, source->paramId);
    finishAction(action);
  }
  bool syncMemberPositions() {
    bool moved = false;
    for (auto& member : members)
      if (auto* w = homeRack->getModule(member.id))
        if (w->box.pos != member.position) {
          member.position = w->box.pos;
          moved = true;
        }
    return moved;
  }
  GroupHistory* beginAction(const std::string& name) {
    if (expanded && syncMemberPositions()) saveGroup();
    auto* action = new GroupHistory;
    action->name = name;
    action->moduleId = module->id;
    action->before.capture();
    action->oldModuleJ = toJson();
    return action;
  }
  void finishAction(GroupHistory* action,
                    history::ComplexAction* parent = nullptr) {
    refreshGeneratedName();
    action->newModuleJ = toJson();
    action->after.capture();
    if (parent)
      parent->push(action);
    else
      APP->history->push(action);
  }
  void exposeSelectionDefaults(const ExposureDefaults& defaults = {});
  void groupAction(bool collapsing, bool exposeDefaults = false,
                   history::ComplexAction* parent = nullptr) {
    if (!module || (!collapsing && (members.empty() || expanded)) ||
        (collapsing && !members.empty() && !expanded))
      return;
    auto* action =
        beginAction(collapsing ? (members.empty() ? "abstract modules"
                                                  : "collapse abstraction")
                               : "expand abstraction");
    bool creating = collapsing && members.empty();
    if (collapsing)
      collapse();
    else
      expand();
    if (collapsing && members.empty()) {
      delete action;
      return;
    }
    if (creating && exposeDefaults) exposeSelectionDefaults();
    finishAction(action, parent);
  }
  void endAction() {
    if (members.empty()) return;
    auto* action = beginAction("end abstraction");
    endAbstraction();
    finishAction(action);
  }
  bool ownedElsewhere(engine::Module* m) const {
    for (auto* w : homeRack->getModules())
      if (auto* group = dynamic_cast<Beekapoo*>(w))
        if (group != this && group->contains(m)) return true;
    return false;
  }
  void syncBoundaryPorts() {
    if (cableMutationDepth()) return;
    for (auto* cable : homeRack->getCompleteCables()) {
      if (inputBridge(cable->cable) || inputRoute(cable->cable)) continue;
      bool in = inputRoute(cable->cable) || contains(cable->cable->inputModule),
           out = contains(cable->cable->outputModule);
      if (in == out) continue;
      auto* port = in ? cable->inputPort : cable->outputPort;
      bool mapped = exposed(port);
      if (in) {
        // An independent cable to a shared destination is not another cable
        // on the shared bus. Give this native boundary its own input.
        mapped = false;
        for (const auto& p : ports)
          mapped |= p.input && p.shared.key < 0 &&
                    p.targets(port->module->id, port->portId);
      }
      if (!mapped) expose(find(port->module->id), port);
    }
  }
  bool canAbsorb(app::ModuleWidget* w) const {
    return module && w && w->module && w != this && w->visible &&
           !contains(w->module) && !ownedElsewhere(w->module);
  }
  bool canAddSelection() const {
    for (auto* w : homeRack->getSelected())
      if (canAbsorb(w)) return true;
    return false;
  }
  void mergeSelection(MergeExposure choice = {});
  void addSelection(history::ComplexAction* parent = nullptr,
                    bool preservePanelRoutes = false) {
    if (!module) return;
    std::vector<app::ModuleWidget*> added;
    for (auto* w : homeRack->getSelected())
      if (canAbsorb(w)) {
        if (dynamic_cast<Beekapoo*>(w)) {
          chooseMergeExposure(this);
          return;
        }
        added.push_back(w);
      }
    if (added.empty()) return;
    if (members.empty() && !editSession) {
      // A merge applies its chosen exposures after restoring all routes.
      groupAction(true, !preservePanelRoutes, parent);
      return;
    }
    auto* action = beginAction("add selected modules to abstraction");
    // Capture the boundary before membership changes. Ports that become
    // entirely internal must stop aliasing their original jacks on the panel.
    std::set<std::pair<int64_t, int>> oldInputs, oldOutputs;
    for (auto* cw : homeRack->getCompleteCables()) {
      auto* c = cw->cable;
      if (inputBridge(c)) continue;
      if (c->inputModule == module) {
        for (const auto& p : ports)
          if (p.route >= 0 && c->inputId == Module::inputBase + p.route)
            oldInputs.insert({p.id, p.portId});
        continue;
      }
      bool in = contains(c->inputModule), out = contains(c->outputModule);
      if (in == out) continue;
      (in ? oldInputs : oldOutputs)
          .insert({(in ? c->inputModule : c->outputModule)->id,
                   in ? c->inputId : c->outputId});
    }
    if (!editSession) closeView();
    bool wasExpanded = expanded;
    size_t firstAdded = members.size();
    std::set<int64_t> addedIds;
    for (auto* registered : added) {
      auto* holder = dynamic_cast<Holder*>(registered);
      auto* w = holder ? holder->original : registered;
      if (!w || !w->module) continue;
      addedIds.insert(w->module->id);
      members.push_back({w->module->id, registered->box.pos, w, holder});
    }
    if (!wasExpanded) placeAddedMembers(firstAdded);
    // An incoming source that has just joined is now an internal wire.
    // Keep remaining outside sources on the shared input, summed by Rack.
    std::set<std::pair<int64_t, int>> internalizedInputs;
    for (auto& p : ports)
      if (p.route >= 0 && p.shared.key < 0 && !preservePanelRoutes) {
        auto* target = originalPort(p);
        auto* proxy = findPort(p);
        for (auto* cw : homeRack->getCompleteCables())
          if (cw->cable->inputModule == module &&
              cw->cable->inputId == proxy->portId &&
              addedIds.count(cw->cable->outputModule->id)) {
            routedCableIds.erase(cw->cable->id);
            rewireInput(cw, target);
            internalizedInputs.insert({p.id, p.portId});
          }
      }
    for (auto* cw : homeRack->getCompleteCables())
      if (contains(cw->cable->inputModule) &&
          contains(cw->cable->outputModule) &&
          (addedIds.count(cw->cable->inputModule->id) ||
           addedIds.count(cw->cable->outputModule->id))) {
        panelCableIds.erase(cw->cable->id);
        internalCableIds.insert(cw->cable->id);
      }
    for (auto it = ports.begin(); it != ports.end();) {
      auto* source = findPort(*it);
      const auto& previous = it->input ? oldInputs : oldOutputs;
      bool affected = previous.count({it->id, it->portId}) ||
                      internalizedInputs.count({it->id, it->portId});
      bool outside = source && boundaryPort(source);
      if (it->route >= 0 && source) {
        outside = false;
        for (auto* cw : homeRack->getCompleteCables())
          if (cw->cable->inputModule == module &&
              cw->cable->inputId == source->portId)
            outside |= !contains(cw->cable->outputModule);
      }
      bool preserveShared = it->route >= 0 && it->shared.key >= 0 &&
                            !homeRack->getCompleteCablesOnPort(source).empty();
      if (source && affected && !outside && !preservePanelRoutes &&
          !preserveShared) {
        if (auto* original = originalPort(*it))
          original->box.pos = it->originalPosition;
        detachInput(*it);
        controls->removeChild(it->face);
        delete it->face;
        it = ports.erase(it);
      } else
        ++it;
    }
    syncBoundaryPorts();
    if (!editSession && !wasExpanded) pack();
    layoutControls();
    saveGroup();
    finishAction(action, parent);
  }
  void removeSelection() {
    if (!expanded || members.empty()) return;
    auto* rack = homeRack;
    std::set<int64_t> removed;
    for (auto* w : rack->getSelected())
      if (contains(w->module)) removed.insert(w->module->id);
    if (removed.empty()) return;
    removeMembers(removed);
  }
  void removeMembers(const std::set<int64_t>& removed) {
    if (removed.empty()) return;
    bool wasExpanded = expanded;
    std::vector<app::ModuleWidget*> released;
    for (const auto& member : members)
      if (removed.count(member.id))
        if (auto* w = homeRack->getModule(member.id)) released.push_back(w);
    std::sort(released.begin(), released.end(),
              [](app::ModuleWidget* a, app::ModuleWidget* b) {
                return a->box.pos.y == b->box.pos.y
                           ? a->box.pos.x < b->box.pos.x
                           : a->box.pos.y < b->box.pos.y;
              });
    auto* action = beginAction("remove selected members from abstraction");
    auto* batch = new TopologyHistory(module->id);
    batch->name = action->name;
    CableMutation mutation;
    if (!releaseSharedInputs(removed, batch)) {
      delete action;
      delete batch;
      return;
    }
    bool editing = bool(editSession);
    if (editing)
      forgetEditedMembers(removed);
    else
      closeView();
    if (!expanded) revealMembers(true);
    for (auto id : removed) subpatchPositions.erase(id);
    pruneSharedInputs(removed);
    for (auto it = ports.begin(); it != ports.end();)
      if (removed.count(it->id)) {
        detachInput(*it);
        controls->removeChild(it->face);
        delete it->face;
        it = ports.erase(it);
      } else
        ++it;
    for (auto it = parameters.begin(); it != parameters.end();)
      if (removed.count(it->id)) {
        controls->removeChild(it->knob);
        delete it->knob;
        it = parameters.erase(it);
      } else
        ++it;
    members.erase(std::remove_if(members.begin(), members.end(),
                                 [&](const Member& member) {
                                   return removed.count(member.id);
                                 }),
                  members.end());
    if (members.empty()) {
      expanded = editing;
      controls->visible = !editing;
      status = editing ? "No modules in this group"
                       : "Abstraction ended — modules remain in rack";
    } else {
      syncBoundaryPorts();
      if (!wasExpanded) pack();
    }
    layoutControls();
    if (editing) {
      // Release into the main patch near the container, outside the editing
      // area. Let Rack find free grid positions without pushing other modules.
      Vec next = editHomePosition() + Vec(box.size.x + RACK_GRID_WIDTH, 0);
      for (auto* w : released) {
        homeRack->setModulePosNearest(w, next);
        next = Vec(w->box.getRight() + RACK_GRID_WIDTH, w->box.pos.y);
      }
    }
    mutation.finish();
    syncBoundaryPorts();
    layoutControls();
    saveGroup();
    finishAction(action, batch);
    reconcileBeekCables();
    APP->history->push(batch);
  }
  void parameterAction(int index, bool recordHistory,
                       history::ComplexAction* parent = nullptr) {
    if (!module || members.empty() || index < 0 || index >= 6) return;
    const int operation = index % 3;
    const bool all = index >= 3;
    auto* own = getModule<Module>();
    float range = own->actionSetting(operation == 0 ? Module::WIGGLE_RANGE
                                                    : Module::RANDOM_RANGE);
    float probability =
        own->actionSetting(operation == 0 ? Module::WIGGLE_PROBABILITY
                                          : Module::RANDOM_PROBABILITY);
    actionPulse[index] = .12f;
    if (operation != 2 &&
        (probability <= 0.f || (operation == 0 && range <= 0.f)))
      return;
    auto* batch =
        recordHistory || parent ? new history::ComplexAction : nullptr;
    if (batch)
      batch->name = std::string(operation == 0   ? "wiggle "
                                : operation == 1 ? "randomize "
                                                 : "initialize ") +
                    (all ? "all Subpatch modules" : "exposed parameters");
    auto change = [&](engine::ParamQuantity* q, bool momentary) {
      if (!q || !q->isBounded()) return;
      if (operation != 2 &&
          APP->engine->getParamHandle(q->module->id, q->paramId))
        return;
      if (operation != 2 && randomLocked(q->module->id, q->paramId)) return;
      if (operation == 2 ? !q->resetEnabled
                         : momentary || (all && !q->randomizeEnabled))
        return;
      if (operation != 2 && probability < 1.f &&
          random::uniform() >= probability)
        return;
      float before = q->getValue();
      if (operation == 2)
        q->reset();
      else if (operation == 1) {
        // Exposed controls use Rack's bounded distribution directly, rather
        // than a module/quantity's custom randomize policy.
        q->engine::ParamQuantity::randomize();
        if (range < 1.f)
          q->setImmediateValue(randomRangeValue(q, q->getValue(), range));
      } else {
        // Full Wiggle is a local nudge: at most 20% of the scaled range.
        float amount = range * .2f;
        q->setImmediateValue(q->fromScaled(clamp(
            q->getScaledValue() + (random::uniform() * 2.f - 1.f) * amount, 0.f,
            1.f)));
      }
      if (batch && before != q->getValue()) {
        auto* action = new history::ParamChange;
        action->moduleId = q->module->id;
        action->paramId = q->paramId;
        action->oldValue = before;
        action->newValue = q->getValue();
        batch->push(action);
      }
    };
    if (all && operation != 0) {
      for (const auto& member : members)
        if (auto* w = find(member.id)) {
          if (operation == 1 && randomLocked(member.id, -1)) continue;
          auto* before = batch ? APP->engine->moduleToJson(w->module) : nullptr;
          if (operation == 1) {
            std::set<int> locked;
            for (const auto& lock : randomLocks)
              if (lock.first == member.id && lock.second >= 0)
                locked.insert(lock.second);
            for (auto* q : w->module->paramQuantities) {
              if (!q) continue;
              auto* button =
                  dynamic_cast<app::Switch*>(w->getParam(q->paramId));
              if (!q->randomizeEnabled || (button && button->momentary) ||
                  APP->engine->getParamHandle(member.id, q->paramId))
                locked.insert(q->paramId);
            }
            if (locked.empty() && range == 1.f && probability == 1.f)
              APP->engine->randomizeModule(w->module);
            else
              randomizeWithLocks(w->module, locked, range, probability);
          } else
            APP->engine->resetModule(w->module);
          if (batch) {
            auto* action = new computerscare::ModuleChange;
            action->moduleId = member.id;
            action->oldModuleJ = before;
            action->newModuleJ = APP->engine->moduleToJson(w->module);
            batch->push(action);
          }
        }
    } else if (all) {
      for (const auto& member : members)
        if (auto* w = find(member.id))
          for (auto* q : w->module->paramQuantities) {
            auto* source =
                q ? dynamic_cast<app::Switch*>(w->getParam(q->paramId))
                  : nullptr;
            change(q, source && source->momentary);
          }
    } else {
      for (const auto& param : parameters)
        if (auto* w = find(param.id))
          change(w->module->getParamQuantity(param.paramId),
                 dynamic_cast<app::Switch*>(param.knob) &&
                     static_cast<app::Switch*>(param.knob)->momentary);
    }
    if (batch) {
      if (batch->isEmpty())
        delete batch;
      else if (parent)
        parent->push(batch);
      else
        APP->history->push(batch);
    }
  }
  void onHoverKey(const HoverKeyEvent& e) override {
    WeakPtr<Beekapoo> safe = this;
    if (arrangeKey(e) || (!arranging && handleKeyboard(e))) {
      e.consume(safe.get());
      return;
    }
    if (arranging) return;
    if (!module || keyboardBlocked()) return;
    if (e.action == GLFW_PRESS && e.key == GLFW_KEY_U &&
        (e.mods & RACK_MOD_MASK) == RACK_MOD_CTRL) {
      if (homeRack->isSelected(this))
        disconnectBeekapooSelection();
      else
        disconnectPanelAction();
      e.consume(this);
      return;
    }
    if (e.action == GLFW_PRESS && !(e.mods & RACK_MOD_MASK) &&
        (e.key == GLFW_KEY_DELETE || e.key == GLFW_KEY_BACKSPACE)) {
      deleteGroupAction();
      e.consume(nullptr);
      return;
    }
    if (e.action == GLFW_PRESS && e.key == GLFW_KEY_D &&
        (e.mods & RACK_MOD_CTRL)) {
      if (homeRack->isSelected(this))
        duplicateBeekapooSelection(e.mods & GLFW_MOD_SHIFT);
      else
        duplicateAction(e.mods & GLFW_MOD_SHIFT);
      e.consume(this);
      return;
    }
    if ((e.action == GLFW_PRESS || e.action == GLFW_REPEAT) &&
        (e.mods & RACK_MOD_MASK) == RACK_MOD_CTRL) {
      if (e.key == GLFW_KEY_C) {
        if (homeRack->isSelected(this))
          copyBeekapooSelection();
        else
          copyClipboard();
        e.consume(this);
        return;
      }
      if (e.key == GLFW_KEY_V && pasteClipboardAction()) {
        e.consume(this);
        return;
      }
    }
    if ((e.action == GLFW_PRESS || e.action == GLFW_REPEAT) &&
        e.key == GLFW_KEY_R && (e.mods & RACK_MOD_MASK) == RACK_MOD_CTRL) {
      parameterAction(1, true);
      e.consume(this);
      return;
    }
    ModuleWidget::onHoverKey(e);
  }
  void collapse() {
    if (!members.empty()) {
      if (!expanded) return;
      closeView();
      // Native Delete and Done/Escape can arrive before the next UI step.
      pruneMissingMembers();
      for (auto& member : members)
        if (auto* w = homeRack->getModule(member.id))
          member.position = w->box.pos;
      for (auto& p : ports)
        if (auto* source = originalPort(p))
          p.originalPosition = source->box.pos;
      syncBoundaryPorts();
      pack();
      saveGroup();
      step();
      return;
    }
    auto* rack = homeRack;
    std::vector<app::ModuleWidget*> selected;
    for (auto* w : rack->getSelected()) {
      if (w == this || !w->module || !w->visible) continue;
      if (dynamic_cast<Beekapoo*>(w) || ownedElsewhere(w->module)) {
        status = "Nested groups are not supported";
        return;
      }
      selected.push_back(w);
    }
    if (selected.empty()) {
      status = "Select some other modules first";
      return;
    }
    for (auto* registered : selected) {
      auto* holder = dynamic_cast<Holder*>(registered);
      auto* w = holder ? holder->original : registered;
      if (!w || !w->module) continue;
      members.push_back({w->module->id, registered->box.pos, w, holder});
    }
    std::vector<std::pair<app::ModuleWidget*, app::PortWidget*>> boundary;
    for (auto* cable : rack->getCompleteCables()) {
      bool in = contains(cable->cable->inputModule);
      bool out = contains(cable->cable->outputModule);
      if (in == out) continue;
      auto* source = in ? cable->inputPort : cable->outputPort;
      auto* w = rack->getModule(source->module->id);
      bool duplicate = false;
      for (const auto& item : boundary)
        if (item.second == source) duplicate = true;
      if (!duplicate) boundary.push_back({w, source});
    }
    for (auto item : boundary) expose(item.first, item.second);
    pack();
    saveGroup();
    status =
        std::to_string(members.size()) + " modules running behind this panel";
    step();
  }
  void syncBypass() {
    auto* m = getModule<Module>();
    if (!m) return;
    bool bypassed = m->isBypassed();
    bool requested =
        m->pendingBypass.exchange(-1, std::memory_order_acq_rel) >= 0;
    // Also covers saved bypass state and new members added while bypassed.
    // Normal un-bypassed playback does not scan or change child bypass states.
    if (bypassed || requested || lastBypass != bypassed)
      for (const auto& member : members)
        if (auto* child = APP->engine->getModule(member.id))
          APP->engine->bypassModule(child, bypassed);
    lastBypass = bypassed;
  }
  void step() override {
    applyTheme();
    if (!module) {
      ModuleWidget::step();
      return;
    }

    stepKeyboard();
    if ((sequenceStatusFrames++ & 7u) == 0) refreshSequenceModified();
    updateSectionAddButtons(homeRack->getMousePos() -
                            getRelativeOffset(Vec(), homeRack));
    generateOnBrowserAdd();
    addSelectionButton->setAvailable(canAddSelection());
    addSelectionButton->box = logoTarget();
    installDevWatcherToolbar();
    returnHighlight = std::max(
        0.f, returnHighlight - float(APP->window->getLastFrameDuration()));
    auto* sizing = getModule<Module>();
    // A generated or restored name can arrive after the compact header
    // was laid out. Active modes also need the title row.
    bool titleRowChanged =
        box.size.x < 210 &&
        (panelMode() == PanelMode::Normal && sizing->getPatchName().empty()) !=
            (headerArtworkArea.size.y == 0);
    if (titleRowChanged || sizing->panelWidth.load() != requestedWidth ||
        sizing->hideControls.load() != controlsHidden) {
      requestedWidth = sizing->panelWidth.load();
      layoutControls();
    }
    if (box.size.x != lastLayoutWidth) {
      requestedWidth = box.size.x;
      layoutControls();
    }
    for (auto& pulse : actionPulse)
      pulse = std::max(0.f, pulse - float(APP->window->getLastFrameDuration()));
    if (auto* m = getModule<Module>())
      if (auto* saved = m->takeRestore()) {
        restore(saved);
        json_decref(saved);
      }
    if (auto* m = getModule<Module>()) {
      unsigned actions =
          m->pendingActions.exchange(0, std::memory_order_relaxed);
      unsigned histories =
          m->pendingHistory.exchange(0, std::memory_order_relaxed);
      for (int i = 0; i < 6; ++i)
        if (actions & (1u << i))
          parameterAction(i, (histories & (1u << i)) != 0);
      // Rack menus and drags can retain native controls and cables. Keep
      // structural triggers queued until Rack releases those references.
      const unsigned structural =
          actions & (Module::RegenerateAction | Module::GrowAction);
      if (structural && (APP->event->getDraggedWidget() || menuOpen())) {
        m->pendingActions.fetch_or(structural, std::memory_order_relaxed);
        actions &= ~structural;
      }
      if (actions & Module::RegenerateAction) regeneratePatch();
      if (actions & Module::GrowAction) growPatch();
      if (actions & Module::SaveStepAction) {
        refreshSequenceModified();
        if (sequenceModified) updateSequenceStep();
      }
      if (actions & Module::SaveNewStepAction) appendSequenceStep();
      if (actions & Module::RecallStepAction) recallSequenceStep();
    }
    // A native Undo can replace a member widget before pruning runs. Rebuild
    // mappings against that restored widget instead of using its old quantity.
    bool replaced = false;
    for (auto& member : members)
      if (!member.widget && homeRack->getModule(member.id)) replaced = true;
    if (replaced) {
      auto* saved = getModule<Module>()->dataToJson();
      if (auto* group = json_object_get(saved, "group")) restore(group);
      json_decref(saved);
    }
    syncBypass();
    if (members.empty()) {
      ModuleWidget::step();
      return;
    }
    // Prune deleted members before stepping their mapped controls. The native
    // deletion transaction also restores this membership on Undo.
    for (const auto& member : members)
      if (!find(member.id)) {
        pruneMissingMembers();
        break;
      }
    if (++appearancePoll % 8 == 0) {
      if (refreshAppearance()) layoutControls();
      refreshGeneratedName();
    }
    if (expanded) {
      syncBoundaryPorts();
      syncInputCables(true);
      if (reconcileCablePresentation()) saveGroup();
      for (auto& p : ports)
        if (auto* source = originalPort(p))
          p.originalPosition = source->box.pos;
      if (syncMemberPositions()) saveGroup();
      ModuleWidget::step();
      return;
    }
    syncInputCables(false);
    positionHiddenMembers();
    for (const auto& member : members)
      if (member.holder) homeRack->select(member.holder.get(), false);
    for (const auto& p : ports) {
      p.face->source = findPort(p);
      if (auto* source = findPort(p)) {
        Vec desired =
            controls->getRelativeOffset(p.face->box.getCenter(), homeRack);
        Vec parentOrigin = source->parent->getRelativeOffset(Vec(), homeRack);
        source->box.pos = desired - source->box.size * .5f - parentOrigin;
      }
    }
    bool presentationChanged = reconcileCablePresentation();
    if (presentationChanged) saveGroup();
    ModuleWidget::step();
  }
  Rect logoTarget() { return headerLogoArea; }
  void draw(const DrawArgs& args) override {
    lettering->box.size = box.size;
    prepareArrangeSnapshot(args);
    drawAroundOpening(args,
                      [&](const DrawArgs& part) { ModuleWidget::draw(part); });
    drawModeHeader(args, panelMode());
    if (arranging) drawArrangement(args);
    if (mergeHighlighted || (returnHighlight > 0 && !editSession)) {
      drawing::drawReturnHighlight(args.vg, box.size,
                                   mergeHighlighted ? .8f : returnHighlight,
                                   COLOR_COMPUTERSCARE_GREEN);
    }
    auto font = computerscare::type::font();
    if (font && module && settings::cpuMeter)
      drawSubpatchCpu(args, font->handle);
  }
  void drawPanelText(const DrawArgs& args) {
    auto font = computerscare::type::font();
    if (titleFrame && titleFrame->visible) {
      Rect area = headerArtworkArea;
      std::string name =
          module ? getModule<Module>()->displayPatchName(appearance.modules)
                 : browserName;
      bool logoOnly =
          name.empty() && (box.size.x <= 90 || headerArtworkArea.size.y == 0);
      if (name.empty() && !logoOnly) name = "Beekapoo";
      name = titleText.get(name, appearance.modules);
      Rect logoArea = logoTarget();
      auto drawHeaderArt = [&](widget::SvgWidget& svg, Rect target) {
        drawing::drawHeaderArt(
            args, svg, target, &svg == &titleArtwork, titleInk,
            appearance.types ^ appearance.manufacturers,
            box.size.x <= 90 || area.pos.y > target.getBottom());
      };
      if (!name.empty() && font) {
        Rect textArea = area;
        nvgSave(args.vg);
        nvgIntersectScissor(args.vg, textArea.pos.x, textArea.pos.y,
                            textArea.size.x, textArea.size.y);
        nvgFontFaceId(args.vg, computerscare::type::handle(
                                   computerscare::type::Face::Display));
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
        auto layout = drawing::layoutHeaderTitle(args.vg, name, textArea.size);
        nvgFillColor(args.vg,
                     darkPanel() ? nvgRGB(235, 235, 235) : nvgRGB(25, 25, 25));
        drawing::drawHeaderTitle(args.vg, name, layout, textArea,
                                 box.size.x < 210);
        nvgRestore(args.vg);
      } else if (!logoOnly)
        drawHeaderArt(titleArtwork, area);
      int pose = addSelectionButton->pose();
      addSelectionButton->drawHover(args.vg, logoArea, darkPanel());
      drawHeaderArt(pose ? addSelectionButton->jaws[pose - 1] : logoArtwork,
                    logoArea);
    }
    if (!font) return;
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, 10);
    nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    for (const auto& h : headings) {
      nvgFillColor(args.vg, (h.output || darkPanel()) ? nvgRGB(231, 231, 231)
                                                      : nvgRGB(56, 56, 56));
      nvgText(args.vg, h.pos.x, h.pos.y,
              h.rendered.get(h.text, appearance.modules).c_str(), nullptr);
    }
    nvgFontSize(args.vg, layoutTier >= 2 ? 9 : 7);
    std::map<std::string, float> labelGroupSizes;
    for (const auto& label : controlLabels) {
      if (label.width <= 0) continue;
      float height = label.maxHeight > 0 ? label.maxHeight : 26;
      int preferred =
          int(std::max(8.f, label.fontSize > 0 ? label.fontSize : 14.f) * 2);
      nvgSave(args.vg);
      nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      if (!label.prepared) {
        for (const auto& original : label.alternatives()) {
          auto text = computerscare::type::alternates(
              label.preserveCase ? original
                                 : labelCase(original, appearance.modules),
              appearance.modules);
          label.preparedText = text;
          // Port names get the same readable size range before and after
          // abbreviation. Never skip a full name because its minimum font
          // would exceed the cell's preferred size.
          int minimum = label.preserveCase ? 6
                        : label.required   ? 13
                        : original == label.text &&
                                abbreviatedLabel(label.text) != label.text
                            ? std::max(20, preferred - 6)
                            : (height < 12 ? 12 : 16);
          minimum = std::min(minimum, preferred);
          for (int halfPoints = preferred; halfPoints >= minimum;
               --halfPoints) {
            label.preparedSize = halfPoints * .5f;
            nvgFontSize(args.vg, label.preparedSize);
            auto measure = [&](const std::string& text) {
              return nvgTextBounds(args.vg, 0, 0, text.c_str(), nullptr,
                                   nullptr);
            };
            label.lines = wholeWordLines(text, label.width - 2, measure);
            nvgTextMetrics(args.vg, nullptr, nullptr, &label.lineHeight);
            label.lineHeight *= 1.02f;
            bool wordsFit = true;
            for (const auto& line : label.lines)
              wordsFit &= measure(line) <= label.width - 2;
            label.readable =
                wordsFit && label.lines.size() * label.lineHeight <= height;
            if (label.readable) break;
          }
          if (label.readable) break;
        }
        if (!label.readable) {
          // Even unusual third-party labels retain a visible identifier.
          // Ordinary layouts reserve >=12 px for it; this is only a last
          // resort for pathological names or an exceptionally dense panel.
          auto choices = label.alternatives();
          auto text = choices.empty() ? std::string("Port") : choices.back();
          text = computerscare::type::alternates(
              label.preserveCase ? text : labelCase(text, appearance.modules),
              appearance.modules);
          nvgFontSize(args.vg, 8);
          float width =
              nvgTextBounds(args.vg, 0, 0, text.c_str(), nullptr, nullptr);
          nvgTextMetrics(args.vg, nullptr, nullptr, &label.lineHeight);
          label.preparedSize =
              8.f *
              std::min(
                  1.f,
                  std::min(
                      std::max(1.f, label.width - 2) / std::max(1.f, width),
                      height / std::max(1.f, label.lineHeight * 1.02f)));
          label.preparedText = text;
          label.lines = {text};
          label.lineHeight =
              std::min(height, label.lineHeight * label.preparedSize / 8.f);
          label.readable = true;
        }
        label.prepared = true;
      }
      if (label.readable && !label.preserveCase && !label.sizingGroup.empty()) {
        auto inserted =
            labelGroupSizes.emplace(label.sizingGroup, label.preparedSize);
        if (!inserted.second)
          inserted.first->second =
              std::min(inserted.first->second, label.preparedSize);
      }
      nvgRestore(args.vg);
    }
    for (const auto& label : controlLabels) {
      if (label.width <= 0) continue;
      auto bounds = label.bounds();
      float height = bounds.size.y, left = bounds.pos.x, top = bounds.pos.y;
      nvgSave(args.vg);
      if (label.readable && !label.preserveCase && !label.sizingGroup.empty()) {
        float size = labelGroupSizes.at(label.sizingGroup);
        if (label.preparedSize > size) {
          label.preparedSize = size;
          nvgFontSize(args.vg, size);
          nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
          label.lines =
              wholeWordLines(label.preparedText, label.width - 2,
                             [&](const std::string& text) {
                               return nvgTextBounds(args.vg, 0, 0, text.c_str(),
                                                    nullptr, nullptr);
                             });
          nvgTextMetrics(args.vg, nullptr, nullptr, &label.lineHeight);
          label.lineHeight *= 1.02f;
        }
      }
      if (!label.readable) {
        nvgRestore(args.vg);
        continue;
      }
      nvgFontSize(args.vg, label.preparedSize);
      if (label.renderedWidth == 0 && !label.targets.empty()) {
        float padding =
            label.targets.front().kind >= moduleHeadingLabel ? 0.f : 6.f;
        for (const auto& line : label.lines)
          label.renderedWidth = std::max(
              label.renderedWidth,
              nvgTextBounds(args.vg, 0, 0, line.c_str(), nullptr, nullptr) +
                  padding);
      }
      nvgIntersectScissor(args.vg, left, top, label.width, height);
      nvgFillColor(args.vg,
                   (label.output ||
                    (label.background >= 0 ? darkFace(faceRGB(label.background))
                                           : darkPanel()))
                       ? nvgRGB(236, 236, 236)
                       : nvgRGB(41, 41, 41));
      nvgTextAlign(args.vg, label.align | NVG_ALIGN_TOP);
      float x = label.align == NVG_ALIGN_CENTER ? label.pos.x : left + 1;
      for (size_t line = 0; line < label.lines.size(); ++line)
        nvgText(args.vg, x, top + line * label.lineHeight,
                label.lines[line].c_str(), nullptr);
      nvgRestore(args.vg);
    }
  }
  void drawLayer(const DrawArgs& args, int layer) override {
    drawAroundOpening(args, [&](const DrawArgs& part) {
      ModuleWidget::drawLayer(part, layer);
    });
    if (layer == 1) paintFrontLocks(args);
  }
  float subpatchCpuPercent() const {
    double seconds = 0;
    for (const auto& member : members)
      seconds += moduleCpuSeconds(APP->engine->getModule(member.id));
    return float(seconds * APP->engine->getSampleRate() * 100.);
  }
  void drawSubpatchCpu(const DrawArgs& args, int font) {
    std::string total =
        box.size.x < 135 ? string::f("Σ %.1f%%", subpatchCpuPercent())
                         : string::f("Subpatch: %.1f%%", subpatchCpuPercent());
    std::string host =
        string::f("%.1f%%", moduleCpuSeconds(module) *
                                APP->engine->getSampleRate() * 100.f);
    nvgSave(args.vg);
    // Retain Rack's native host plot. Repaint only the footer so both labels
    // share a font size, rather than squeezing the total beside larger text.
    float y = box.size.y - BND_WIDGET_HEIGHT;
    bndMenuBackground(args.vg, 0, y, box.size.x, BND_WIDGET_HEIGHT,
                      BND_CORNER_ALL);
    nvgFontFaceId(args.vg, font);
    float size = 10.f;
    nvgFontSize(args.vg, size);
    nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    float totalWidth =
        nvgTextBounds(args.vg, 0, 0, total.c_str(), nullptr, nullptr);
    float hostWidth =
        nvgTextBounds(args.vg, 0, 0, host.c_str(), nullptr, nullptr);
    float available = std::max(1.f, box.size.x - 10.f);
    if (totalWidth + hostWidth > available)
      size *= available / (totalWidth + hostWidth);
    nvgFontSize(args.vg, size);
    nvgFillColor(args.vg, componentlibrary::SCHEME_ORANGE);
    nvgText(args.vg, 3, y + BND_WIDGET_HEIGHT * .5f, total.c_str(), nullptr);
    nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
    nvgFillColor(args.vg, nvgRGB(180, 180, 180));
    nvgText(args.vg, box.size.x - 3, y + BND_WIDGET_HEIGHT * .5f, host.c_str(),
            nullptr);
    nvgRestore(args.vg);
  }
  void appendContextMenu(ui::Menu* menu) override {
    if (!module) return;
    wrapPresetMenu(menu);
    // Keep Rack's item labels, shortcuts and order while routing group-aware
    // actions through Beekapoo.
    for (auto next = menu->children.begin(); next != menu->children.end();) {
      auto* item = dynamic_cast<ui::MenuItem*>(*next++);
      if (!item) continue;
      char key = item->rightText.empty() ? 0 : item->rightText.back();
      std::function<void()> action;
      bool deleting = item->text == "Delete";
      if (deleting) {
        action = [this] { deleteGroupAction(); };
      } else if (item->text == "Duplicate" || key == 'D') {
        bool withCables = item->text.find("with cables") != std::string::npos ||
                          item->rightText.find("Shift") != std::string::npos ||
                          item->rightText.find("⇧") != std::string::npos;
        action = [this, withCables] { duplicateAction(withCables); };
      } else if (key == 'U') {
        action = [this] { disconnectPanelAction(); };
      }
      if (!action) continue;
      menu->addChildAbove(createMenuItem(item->text, item->rightText, action,
                                         item->disabled, deleting),
                          item);
      menu->removeChild(item);
      delete item;
    }

    if (!menu->children.empty()) menu->addChild(new ui::MenuSeparator);
    menu->addChild(createMenuLabel("Subpatch"));
    menu->addChild(createMenuItem("Edit Subpatch",
                                  menuShortcut(KeyAction::Edit),
                                  [this] { editSubpatch(); }));
    renameMenu(menu);
    menu->addChild(
        createMenuItem("Load Subpatch…", "", [this] { loadBeekDialog(); }));
    menu->addChild(createMenuItem(
        quickSaveSubpatchLabel, menuShortcut(KeyAction::Save),
        [this] { saveBeekVersionAction(); }, members.empty()));
    menu->addChild(createMenuItem(
        "Save Subpatch...", "", [this] { saveBeekDialog(); }, members.empty()));
    menu->addChild(
        createMenuItem("Eject Subpatch", "", [this] { ejectAction(); }));
    if (canAddSelection()) {
      menu->addChild(new ui::MenuSeparator);
      menu->addChild(createMenuItem("Add selected modules", "",
                                    [this] { addSelection(); }));
    }

    menu->addChild(new ui::MenuSeparator);
    menu->addChild(createMenuLabel("Controls"));
    appendArrangeMenu(menu);
    appendLabelsMenu(menu);
    appendClearExposureMenu(menu);
    appendExposureLock(menu);
    menu->addChild(
        createSubmenuItem("Random ranges", "", [this](ui::Menu* sub) {
          for (int id : {Module::RANDOM_RANGE, Module::RANDOM_PROBABILITY,
                         Module::WIGGLE_RANGE, Module::WIGGLE_PROBABILITY}) {
            auto* slider = new ui::Slider;
            slider->quantity = getModule<Module>()->getParamQuantity(id);
            slider->box.size.x = 250.f;
            sub->addChild(slider);
          }
        }));
    menu->addChild(createSubmenuItem("Sequencer", "", [this](ui::Menu* child) {
      appendSequenceMenu(child);
    }));
    menu->addChild(new ui::MenuSeparator);
    menu->addChild(createMenuLabel("View"));
    appendControlsVisibility(menu);
    themeMenu(menu);
    static const char* const arrangements[] = {
        "By control type", "Parameters by module", "All controls by module"};
    appendArrangementMenu(menu);
    menu->addChild(createSubmenuItem("Plugin settings", "", [](ui::Menu* sub) {
      auto addPreference = [sub](const char* label, bool Preferences::* value) {
        sub->addChild(createCheckMenuItem(
            label, "", [value] { return preferences().*value; },
            [value] {
              auto& prefs = preferences();
              prefs.*value = !(prefs.*value);
              prefs.save();
            }));
      };
      addPreference("Show \"Create Beekapoo\" in Rack menus",
                    &Preferences::showCreateBeekapoo);

      addPreference("Disable keyboard shortcuts",
                    &Preferences::disablePanelShortcuts);
      sub->addChild(new ui::MenuSeparator);
      sub->addChild(createMenuLabel("New Beekapoos"));
      addPreference("Start new Beekapoos empty", &Preferences::startEmpty);
      sub->addChild(createSubmenuItem(
          "Panel arrangement", arrangements[preferences().arrangement],
          [](ui::Menu* choices) {
            for (int mode = 0; mode < 3; ++mode)
              choices->addChild(createCheckMenuItem(
                  arrangements[mode], "",
                  [mode] { return preferences().arrangement == mode; },
                  [mode] {
                    preferences().arrangement = mode;
                    preferences().save();
                  }));
          }));
      addPreference("Hide Beekapoo controls", &Preferences::hideControls);
      addPreference("Lock exposure", &Preferences::lockExposure);
    }));
  }
  void appendControlsVisibility(ui::Menu* menu) {
    WeakPtr<Beekapoo> live = this;
    menu->addChild(createCheckMenuItem(
        "Hide Beekapoo controls", "",
        [live] { return live && live->controlsHidden; },
        [live] {
          if (!live || !live->module) return;
          auto* action = live->beginAction("toggle Beekapoo controls");
          live->getModule<Module>()->hideControls.store(!live->controlsHidden);
          live->layoutControls();
          live->saveGroup();
          live->finishAction(action);
        }));
  }
  bool exposureLocked() {
    auto* state = getModule<Module>();
    return state && state->lockExposure.load();
  }
  void appendExposureLock(ui::Menu* menu) {
    WeakPtr<Beekapoo> live = this;
    menu->addChild(createCheckMenuItem(
        "Lock exposure", "", [live] { return live && live->exposureLocked(); },
        [live] {
          if (!live || !live->module) return;
          auto* action = live->beginAction("toggle exposure lock");
          live->getModule<Module>()->lockExposure.store(
              !live->exposureLocked());
          live->updateSectionAddButtons(Vec(-1, -1));
          live->finishAction(action);
        }));
  }
};
// Closest collision-free placement of a complete rectangular subpatch. Sweep
// obstacle row boundaries, merging forbidden grid columns in each row. This
// runs only on Eject and never moves unrelated modules.
Vec closestEjectPosition(Beekapoo* group, Vec size) {
  std::vector<Rect> obstacles;
  for (auto* outside : group->homeRack->getModules())
    if (outside != group && outside->visible &&
        !group->contains(outside->module))
      obstacles.push_back(outside->box);
  bool fits = true;
  for (auto& obstacle : obstacles)
    if (Rect(group->box.pos, size).intersects(obstacle)) fits = false;
  if (fits) return group->box.pos;
  // Anchor the start of the released block near the owner. Centering a
  // wide subpatch could put its first modules several screens to the left.
  Vec desired = group->box.pos;
  std::set<int> rows;
  rows.insert(int(std::floor(desired.y / RACK_GRID_HEIGHT)));
  rows.insert(int(std::ceil(desired.y / RACK_GRID_HEIGHT)));
  rows.insert(int(std::round(group->box.pos.y / RACK_GRID_HEIGHT)));
  for (auto& obstacle : obstacles) {
    rows.insert(int(std::floor((obstacle.pos.y - size.y) / RACK_GRID_HEIGHT)));
    rows.insert(int(std::ceil(obstacle.getBottom() / RACK_GRID_HEIGHT)));
  }
  Vec best = group->box.pos;
  double bestDistance = INFINITY;
  for (int row : rows) {
    float y = row * RACK_GRID_HEIGHT;
    std::vector<std::pair<int, int>> blocked, merged;
    for (auto& obstacle : obstacles)
      if (y < obstacle.getBottom() && y + size.y > obstacle.pos.y) {
        int left =
            int(std::floor((obstacle.pos.x - size.x) / RACK_GRID_WIDTH)) + 1;
        int right = int(std::ceil(obstacle.getRight() / RACK_GRID_WIDTH)) - 1;
        if (left <= right) blocked.emplace_back(left, right);
      }
    std::sort(blocked.begin(), blocked.end());
    for (auto interval : blocked) {
      if (!merged.empty() && interval.first <= merged.back().second + 1)
        merged.back().second = std::max(merged.back().second, interval.second);
      else
        merged.push_back(interval);
    }
    for (int target : {int(std::floor(desired.x / RACK_GRID_WIDTH)),
                       int(std::ceil(desired.x / RACK_GRID_WIDTH))}) {
      int left = target, right = target;
      for (auto interval : merged)
        if (target >= interval.first && target <= interval.second) {
          left = interval.first - 1;
          right = interval.second + 1;
          break;
        }
      for (int column : {left, right}) {
        Vec candidate(column * RACK_GRID_WIDTH, y);
        Vec distance = candidate - desired;
        double score =
            double(distance.x) * distance.x + double(distance.y) * distance.y;
        if (score < bestDistance) {
          bestDistance = score;
          best = candidate;
        }
      }
    }
  }
  return best;
}
#include "Beekapoo/patch/BeekapooSharedInputRelease.hpp"
void Beekapoo::ejectAction(history::ComplexAction* parentAction,
                           bool releaseShared) {
  if (!module) return;
  ReleasedSharedInputs routes(this, releaseShared);
  if (routes.adapterCount() && !routes.model) {
    status =
        "Install VCV Free to preserve disconnected shared-input silence when "
        "ejecting";
    return;
  }
  auto* change = beginAction("eject Subpatch");
  ejecting = true;
  closeView();
  std::vector<int64_t> released;
  for (auto& member : members) released.push_back(member.id);
  Vec minimum(INFINITY, INFINITY), maximum(-INFINITY, -INFINITY);
  for (auto& member : members)
    if (auto* w = member.widget.get()) {
      minimum.x = std::min(minimum.x, member.position.x);
      minimum.y = std::min(minimum.y, member.position.y);
      maximum.x = std::max(maximum.x, member.position.x + w->box.size.x);
      maximum.y = std::max(maximum.y, member.position.y + w->box.size.y);
    }
  if (minimum.isFinite()) {
    Vec origin =
        closestEjectPosition(this, maximum - minimum + Vec(routes.width(), 0));
    routes.position = origin + Vec(maximum.x - minimum.x, 0);
    for (auto& member : members) member.position += origin - minimum;
    revealMembers(false);
  }
  endAbstraction();
  homeRack->deselectAll();
  for (auto id : released)
    if (auto* w = homeRack->getModule(id)) homeRack->select(w, true);
  change->newModuleJ = toJson();
  change->after.capture();
  auto* removal = new history::ModuleRemove;
  removal->setModule(this);
  auto* batch = new history::ComplexAction;
  batch->name = "eject Subpatch";
  batch->push(change);
  routes.install(this, batch);
  for (auto* cable : homeRack->getCompleteCables())
    if (cable->cable->inputModule == module ||
        cable->cable->outputModule == module) {
      auto* action = new history::CableRemove;
      action->setCable(cable);
      batch->push(action);
      homeRack->removeCable(cable);
      delete cable;
    }
  batch->push(removal);
  if (parentAction)
    parentAction->push(batch);
  else
    APP->history->push(batch);
  homeRack->removeModule(this);
  delete this;
}
void GroupHistory::apply(bool forward) {
  auto* rack = APP->scene->rack;
  auto* scroll = APP->scene->rackScroll;
  auto* group = dynamic_cast<Beekapoo*>(rack->getModule(moduleId));
  bool editing = group && group->editSession;
  bool wasArranging = group && group->arranging;
  Vec offset = scroll->getGridOffset();
  float zoom = scroll->getZoom();
  CableMutation mutation;
  if (forward)
    history::ModuleChange::redo();
  else
    history::ModuleChange::undo();
  if (group) group->step();
  (forward ? after : before).restore();
  mutation.finish();
  reconcileBeekCables();
  if (!group) return;
  // Restoring the group temporarily empties its member list during layout.
  if (wasArranging && !group->arranging && !group->members.empty())
    group->toggleArrange();
  group->resetNameTopology();
  if (editing && group->editSession) {
    scroll->setZoom(zoom);
    scroll->setGridOffset(offset);
    if (forward && revealOnRedo >= 0)
      group->revealEditedModule(group->find(revealOnRedo));
  } else {
    group->focusEditedMembers();
  }
}
void TopologyHistory::resetName() {
  if (auto* group = dynamic_cast<Beekapoo*>(APP->scene->rack->getModule(owner)))
    group->resetNameTopology();
}
// These implementation fragments depend on the definitions above and on
// preceding fragments; keep their dependency order when formatting.
// clang-format off
#include "Beekapoo/patch/BeekapooCablePresentation.hpp"
#include "Beekapoo/patch/BeekapooExposure.hpp"
#include "Beekapoo/generation/BeekapooGenerationCatalog.hpp"
#include "Beekapoo/generation/BeekapooGenerator.hpp"
#include "Beekapoo/panel/BeekapooBrowserPreview.hpp"
#include "Beekapoo/generation/BeekapooGrowth.hpp"
#include "Beekapoo/patch/BeekapooImportDialog.hpp"
#include "Beekapoo/patch/BeekapooInputRoutes.hpp"
#include "Beekapoo/editing/BeekapooModuleSetEditor.hpp"
#include "Beekapoo/editing/BeekapooNameEditor.hpp"
#include "Beekapoo/editing/BeekapooLabelEditor.hpp"
#include "Beekapoo/editing/BeekapooControlExposure.hpp"
#include "Beekapoo/patch/BeekapooPatchFile.hpp"
#include "Beekapoo/patch/BeekapooSelectionPorts.hpp"
#include "Beekapoo/patch/BeekapooPortable.hpp"
#include "Beekapoo/editing/BeekapooRackEdit.hpp"
#include "Beekapoo/editing/BeekapooRackHooks.hpp"
#include "Beekapoo/patch/BeekapooSectionAdd.hpp"
#include "Beekapoo/editing/BeekapooSubview.hpp"
#include "Beekapoo/drawing/BeekapooArrangeSnapshot.hpp"
// clang-format on
}  // namespace beekapoo
void installBeekapooRackHooks() { beekapoo::installRackHooks(); }
Model* modelComputerscareBeekapoo =
    createModel<beekapoo::Module, beekapoo::Beekapoo>("computerscare-beekapoo");
