#include <osdialog.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#include "../BlunchLanguage/BlunchLanguage.hpp"
#include "../Computerscare.hpp"
#include "../ComputerscarePolyModule.hpp"
#include "../ComputerscareResizableHandle.hpp"
#include "../ComputerscareTextEditor.hpp"
#include "../ComputerscareTextEditorLayout.hpp"
#include "../ComputerscareTextEditorTheme.hpp"
#include "../ModifierMouseControl.hpp"
#include "../Phlooper/Block.hpp"
#include "../Phlooper/Dropdown.hpp"
#include "../components/VisualPanelMode.hpp"
#include "BlunchEditorViews.hpp"
#include "BlunchKeyboardShortcuts.hpp"
#include "BlunchProgramCompiler.hpp"
#include "BlunchRandomConfig.hpp"
#include "BlunchRandomProgram.hpp"
#include "BlunchSequencerEngine.hpp"
#include "BlunchSequencerRuntime.hpp"
#include "ClockPhase.hpp"
#include "ControlCv.hpp"
#include "TimeBake.hpp"

struct BlunchLineInfo {
  int begin = 0;
  int end = 0;
  std::string text;
};

struct BlunchAllViewTextPosition {
  int line = 0;
  int column = 0;
};

static thread_local int blunchProcessingChannel = -1;
static const float EXTERNAL_TIMING_DISPLAY_PULSE_SECONDS = 0.14f;
static const int BLUNCH_WAIT_MODE_COUNT = 10;
static const std::string BLUNCH_WAIT_MODE_NAMES[BLUNCH_WAIT_MODE_COUNT] = {
    "Immediate",  "Clock",      "Block",      "Line",       "Page",
    "External W", "External X", "External Y", "External Z", "Next visit"};
static const std::string BLUNCH_WAIT_MODE_DESCRIPTIONS[BLUNCH_WAIT_MODE_COUNT] =
    {"Activate submitted text immediately.",
     "Wait for the next clock pulse.",
     "Wait for the current block to finish.",
     "Wait for the current line to finish.",
     "Wait until the sequence wraps to the first line.",
     "Wait for external clock W.",
     "Wait for external clock X.",
     "Wait for external clock Y.",
     "Wait for external clock Z.",
     "Apply each edited line on its next visit or repetition."};
static const int BLUNCH_ADVANCE_MODE_COUNT = 6;
static const std::string BLUNCH_ADVANCE_MODE_NAMES[BLUNCH_ADVANCE_MODE_COUNT] =
    {"Off",        "Automatic",  "External W",
     "External X", "External Y", "External Z"};
static const std::string
    BLUNCH_LINE_ADVANCE_MODE_DESCRIPTIONS[BLUNCH_ADVANCE_MODE_COUNT] = {
        "Do not advance lines automatically.",
        "Advance to the next line when the current line finishes.",
        "Advance to the next line on external clock W.",
        "Advance to the next line on external clock X.",
        "Advance to the next line on external clock Y.",
        "Advance to the next line on external clock Z."};
static const std::string
    BLUNCH_BLOCK_ADVANCE_MODE_DESCRIPTIONS[BLUNCH_ADVANCE_MODE_COUNT] = {
        "Repeat the current block until advanced manually.",
        "Advance to the next block when the current block finishes.",
        "Advance to the next block on external clock W.",
        "Advance to the next block on external clock X.",
        "Advance to the next block on external clock Y.",
        "Advance to the next block on external clock Z."};
static const int BLUNCH_RUN_INPUT_MODE_COUNT = 2;
static const std::string
    BLUNCH_RUN_INPUT_MODE_NAMES[BLUNCH_RUN_INPUT_MODE_COUNT] = {
        "Gate", "Trigger toggle"};

static BlunchLineInfo getLineInfo(const std::string& text, int line) {
  BlunchLineInfo info;
  int currentLine = 0;
  int length = text.size();
  info.begin = 0;

  for (int i = 0; i < length; i++) {
    if (currentLine == line) {
      info.begin = i;
      break;
    }
    if (text[i] == '\n') {
      currentLine++;
      info.begin = i + 1;
    }
  }

  if (line > currentLine) {
    info.begin = length;
  }

  info.end = length;
  for (int i = info.begin; i < length; i++) {
    if (text[i] == '\n') {
      info.end = i;
      break;
    }
  }
  info.text = text.substr(info.begin, info.end - info.begin);
  return info;
}

static int getLineCount(const std::string& text) {
  int count = 1;
  for (size_t i = 0; i < text.size(); i++) {
    if (text[i] == '\n') {
      count++;
    }
  }
  return count;
}

static BlunchAllViewTextPosition getAllViewTextPositionForOffset(
    const std::string& text, int offset) {
  BlunchAllViewTextPosition position;
  int clampedOffset = std::max(0, std::min(offset, (int)text.size()));
  for (int i = 0; i < clampedOffset; i++) {
    if (text[i] == '\n') {
      position.line++;
      position.column = 0;
    } else {
      position.column++;
    }
  }
  return position;
}

static int getOffsetForAllViewTextPosition(const std::string& text,
                                           BlunchAllViewTextPosition position) {
  BlunchLineInfo lineInfo = getLineInfo(text, position.line);
  return std::min(lineInfo.begin + std::max(0, position.column), lineInfo.end);
}

static bool isBlankLine(const std::string& text) {
  for (size_t i = 0; i < text.size(); i++) {
    if (std::isspace(static_cast<unsigned char>(text[i])) == 0) {
      return false;
    }
  }
  return true;
}

static int mapBlunchSourceOffsetToVisibleLine(const BlunchLineInfo& sourceLine,
                                              const BlunchLineInfo& visibleLine,
                                              int sourceOffset) {
  int relativeOffset = sourceOffset - sourceLine.begin;
  return std::max(
      visibleLine.begin,
      std::min(visibleLine.begin + relativeOffset, visibleLine.end));
}

static void addBlunchProgressHighlight(
    std::vector<ComputerscareTextHighlight>& highlights,
    const blunch::sequencer::RepeatProgress& progress,
    const BlunchLineInfo& sourceLine, const BlunchLineInfo& visibleLine,
    NVGcolor progressColor = COLOR_COMPUTERSCARE_GREEN) {
  ComputerscareTextHighlight highlight;
  highlight.begin = mapBlunchSourceOffsetToVisibleLine(sourceLine, visibleLine,
                                                       progress.begin);
  highlight.end =
      std::max(highlight.begin, mapBlunchSourceOffsetToVisibleLine(
                                    sourceLine, visibleLine, progress.end));
  highlight.hasBackground = false;
  highlight.hasProgress = true;
  highlight.progress = progress.progress;
  highlight.progressSegments = progress.segments;
  highlight.progressColor = progressColor;
  if (highlight.begin < highlight.end) {
    highlights.push_back(highlight);
  }
}

static void addBlunchSequencerHighlights(
    std::vector<ComputerscareTextHighlight>& highlights,
    const BlunchSequencerRuntime& seq, const BlunchLineInfo& sourceLine,
    const BlunchLineInfo& visibleLine, bool includeClockProgress,
    int displayStyle, bool showBars,
    const computerscare::text_editor::Theme& theme =
        computerscare::text_editor::editorTheme(0)) {
  ComputerscareTextHighlight tokenHighlight;
  tokenHighlight.begin = mapBlunchSourceOffsetToVisibleLine(
      sourceLine, visibleLine, seq.activeHighlightBegin);
  tokenHighlight.end =
      std::max(tokenHighlight.begin,
               mapBlunchSourceOffsetToVisibleLine(sourceLine, visibleLine,
                                                  seq.activeHighlightEnd));
  tokenHighlight.hasBackground =
      displayStyle <= 1 && seq.activeClockDisplayPulse > 0.001f;
  unsigned char pulseAlpha = (unsigned char)std::min(
      0xbb, 0x30 + (int)(seq.activeClockDisplayPulse * 0x75));
  tokenHighlight.background = nvgTransRGBA(theme.token, pulseAlpha);
  tokenHighlight.hasBorder =
      displayStyle == 0 ||
      (displayStyle == 4 && seq.activeClockDisplayPulse > .001f);
  tokenHighlight.borderWidth = .8f;
  tokenHighlight.borderDistortion = .75f;
  tokenHighlight.backgroundDistortion =
      (displayStyle <= 1 || displayStyle == 4) ? 2.f : 0.f;
  tokenHighlight.border = nvgTransRGBA(
      theme.yellow,
      displayStyle == 4
          ? (unsigned char)(221.f *
                            std::max(
                                0.f,
                                std::min(1.f, seq.activeClockDisplayPulse)))
          : 0xdd);
  tokenHighlight.hasProgress =
      showBars && includeClockProgress && seq.running &&
      !blunch::sequencer::activeStepUsesExternalClock(seq);
  if (displayStyle == 2) {
    tokenHighlight.hasBackground = false;
    tokenHighlight.hasForeground = true;
    // Share the box display's trigger envelope and decay timing.
    float flash = std::max(0.f, std::min(1.f, seq.activeClockDisplayPulse));
    tokenHighlight.foreground = nvgLerpRGBA(theme.yellow, theme.green, flash);
  }
  tokenHighlight.progress = seq.activeClockRamp;
  tokenHighlight.progressColor = theme.green;
  if (tokenHighlight.begin < tokenHighlight.end) {
    highlights.push_back(tokenHighlight);
  }

  if (!seq.activeProgram.empty() && seq.activeProgramIndex >= 0 &&
      seq.activeProgramIndex < (int)seq.activeProgram.size() &&
      displayStyle != 3 && seq.activeExternalTimingDisplayPulse > 0.001f) {
    const BlunchProgramStep& step = seq.activeProgram[seq.activeProgramIndex];
    int externalTimingBegin = 0;
    int externalTimingEnd = 0;
    if (step.hasTotalDurationGroup && step.totalDurationIsTickCount &&
        step.totalDurationExternalClockInput >= 0) {
      externalTimingBegin = step.totalDurationHighlightBegin;
      externalTimingEnd = step.totalDurationHighlightEnd;
    } else if (!step.hasDuration && step.repeatExternalClockInput >= 0) {
      externalTimingBegin = step.repeatHighlightBegin;
      externalTimingEnd = step.repeatHighlightEnd;
    }

    if (externalTimingEnd > externalTimingBegin) {
      ComputerscareTextHighlight externalTimingHighlight;
      externalTimingHighlight.begin = mapBlunchSourceOffsetToVisibleLine(
          sourceLine, visibleLine, externalTimingBegin);
      externalTimingHighlight.end =
          std::max(externalTimingHighlight.begin,
                   mapBlunchSourceOffsetToVisibleLine(sourceLine, visibleLine,
                                                      externalTimingEnd));
      externalTimingHighlight.hasBackground = displayStyle <= 1;
      externalTimingHighlight.hasBorder = displayStyle == 4;
      externalTimingHighlight.borderWidth = .8f;
      externalTimingHighlight.backgroundDistortion =
          (displayStyle <= 1 || displayStyle == 4) ? 2.f : 0.f;
      externalTimingHighlight.hasForeground = displayStyle == 2;
      externalTimingHighlight.foreground = theme.green;
      float externalTimingFade =
          std::max(0.f, std::min(seq.activeExternalTimingDisplayPulse /
                                     EXTERNAL_TIMING_DISPLAY_PULSE_SECONDS,
                                 1.f));
      unsigned char externalTimingAlpha =
          (unsigned char)(0xbb * externalTimingFade);
      externalTimingHighlight.background =
          nvgTransRGBA(theme.token, externalTimingAlpha);
      externalTimingHighlight.border = nvgTransRGBA(
          theme.yellow, (unsigned char)(221.f * externalTimingFade));
      if (externalTimingHighlight.begin < externalTimingHighlight.end) {
        highlights.push_back(externalTimingHighlight);
      }
    }
  }

  if (!showBars) return;

  std::vector<blunch::sequencer::TimingScopeProgress> scopeProgress =
      blunch::sequencer::getActiveTimingScopeProgressHighlights(seq);
  for (size_t i = 0; i < scopeProgress.size(); i++) {
    addBlunchProgressHighlight(highlights, scopeProgress[i], sourceLine,
                               visibleLine, theme.green);
  }
}

static const blunch::language::RandomChoiceAst& chooseRandomChoice(
    const blunch::language::ClockLiteralAst& ast) {
  size_t choiceIndex =
      std::min((size_t)(random::uniform() * ast.randomChoices.size()),
               ast.randomChoices.size() - 1);
  return ast.randomChoices[choiceIndex];
}

static const blunch::language::RandomChoiceAst& chooseRandomChoice(
    const blunch::language::ClockLiteralAst& ast, float randomValue) {
  size_t choiceIndex =
      std::min((size_t)(randomValue * ast.randomChoices.size()),
               ast.randomChoices.size() - 1);
  return ast.randomChoices[choiceIndex];
}

static double sampleRandomChoiceValue(
    const blunch::language::RandomChoiceAst& choice) {
  double lowValue = std::min(choice.minValue, choice.maxValue);
  double highValue = std::max(choice.minValue, choice.maxValue);
  if (highValue <= lowValue) {
    return lowValue;
  }
  return lowValue + random::uniform() * (highValue - lowValue);
}

static double sampleRandomChoiceValue(
    const blunch::language::RandomChoiceAst& choice, float randomValue) {
  double lowValue = std::min(choice.minValue, choice.maxValue);
  double highValue = std::max(choice.minValue, choice.maxValue);
  if (highValue <= lowValue) {
    return lowValue;
  }
  return lowValue + randomValue * (highValue - lowValue);
}

static int sampleRandomChoiceInteger(
    const blunch::language::RandomChoiceAst& choice) {
  int lowValue = (int)std::min(choice.minValue, choice.maxValue);
  int highValue = (int)std::max(choice.minValue, choice.maxValue);
  if (highValue <= lowValue) {
    return lowValue;
  }
  return lowValue +
         (int)std::floor(random::uniform() * (float)(highValue - lowValue + 1));
}

static int sampleRandomChoiceInteger(
    const blunch::language::RandomChoiceAst& choice, float randomValue) {
  int lowValue = (int)std::min(choice.minValue, choice.maxValue);
  int highValue = (int)std::max(choice.minValue, choice.maxValue);
  if (highValue <= lowValue) {
    return lowValue;
  }
  return lowValue +
         (int)std::floor(randomValue * (float)(highValue - lowValue + 1));
}

struct BlunchSeedParamQuantity : ParamQuantity {
  std::string getDisplayValueString() override {
    return getValue() == 0.f ? "Random"
                             : ParamQuantity::getDisplayValueString();
  }
};

struct BlunchGateLengthParamQuantity : ParamQuantity {
  std::string getString() override;
};

struct BlunchSpeedOfTimeParamQuantity : ParamQuantity {
  std::string getDisplayValueString() override {
    float exponent = getValue();
    float factor = std::pow(2.f, exponent);
    if (std::fabs(factor - 1.f) < 0.0001f) {
      return "*1";
    }
    if (factor > 1.f) {
      return string::f("*%.3g", factor);
    }
    return string::f("/%.3g", 1.f / factor);
  }
};

struct BlunchWaitModeParamQuantity : SwitchQuantity {
  std::string getDisplayValueString() override {
    int mode = std::max(
        0, std::min((int)std::round(getValue()), BLUNCH_WAIT_MODE_COUNT - 1));
    return BLUNCH_WAIT_MODE_NAMES[mode];
  }

  std::string getString() override {
    return getLabel() + "\n" + getDisplayValueString();
  }

  std::string getDescription() override {
    int mode = std::max(
        0, std::min((int)std::round(getValue()), BLUNCH_WAIT_MODE_COUNT - 1));
    return BLUNCH_WAIT_MODE_DESCRIPTIONS[mode];
  }
};

struct BlunchAdvanceModeParamQuantity : SwitchQuantity {
  std::string getDisplayValueString() override {
    int mode = std::max(0, std::min((int)std::round(getValue()),
                                    BLUNCH_ADVANCE_MODE_COUNT - 1));
    return BLUNCH_ADVANCE_MODE_NAMES[mode];
  }

  std::string getString() override {
    return getLabel() + "\n" + getDisplayValueString();
  }

  std::string getDescription() override {
    int mode = std::max(0, std::min((int)std::round(getValue()),
                                    BLUNCH_ADVANCE_MODE_COUNT - 1));
    if (getLabel() == "Block advance") {
      return BLUNCH_BLOCK_ADVANCE_MODE_DESCRIPTIONS[mode];
    }
    return BLUNCH_LINE_ADVANCE_MODE_DESCRIPTIONS[mode];
  }
};

struct ComputerscareBlunch : ComputerscarePolyModule {
  static constexpr float CLOCK_BPM = 120.f;
  static constexpr float CLOCK_HZ = CLOCK_BPM / 60.f;
  static constexpr float MIN_WIDTH = 240.f;
  static constexpr int MAX_POLY_CHANNELS = 16;
  enum SeededRandomRole {
    SEEDED_RANDOM_CLOCK = 1,
    SEEDED_RANDOM_PROBABILITY = 2,
    SEEDED_RANDOM_REPEAT = 3,
    SEEDED_RANDOM_TOTAL_DURATION = 4
  };

  enum ParamIds {
    SPEED_OF_TIME_PARAM,
    POLY_CHANNELS_PARAM,
    AUTO_ADVANCE_PARAM,
    EDITOR_FONT_SIZE_PARAM,
    EDITOR_FONT_WIDTH_PARAM,
    EDITOR_FONT_HEIGHT_PARAM,
    EDITOR_LETTER_SPACING_PARAM,
    AUTO_BLOCK_ADVANCE_PARAM,
    RUN_PARAM,
    SEED_PARAM,
    WAIT_MODE_PARAM,
    EDITOR_LINE_HEIGHT_PARAM,
    CLOCK_OUTPUT_MODE_PARAM,
    GATE_LENGTH_PARAM,
    LIVE_APPLY_PARAM,
    LINE_SCAN_PARAM,
    BLOCK_SCAN_PARAM,
    NUM_PARAMS
  };
  enum InputIds {
    EXTERNAL_CLOCK_W_INPUT,
    EXTERNAL_CLOCK_X_INPUT,
    EXTERNAL_CLOCK_Y_INPUT,
    EXTERNAL_CLOCK_Z_INPUT,
    ADVANCE_TOKEN_INPUT,
    ADVANCE_INPUT = ADVANCE_TOKEN_INPUT,
    ADVANCE_LINE_INPUT,
    RESET_BLOCK_INPUT,
    RESET_INPUT = RESET_BLOCK_INPUT,
    RESET_LINE_INPUT,
    RESET_SEQUENCE_INPUT,
    RUN_INPUT,
    TIME_CV_INPUT,
    SEED_CV_INPUT,
    GATE_LENGTH_CV_INPUT,
    NUM_INPUTS
  };
  enum OutputIds {
    CLOCK_OUTPUT,
    EOC1_OUTPUT,
    EOC2_OUTPUT,
    EOC3_OUTPUT,
    PHASE_OUTPUT,
    NUM_OUTPUTS
  };
  enum LightIds { SYNTAX_ERROR_LIGHT, NUM_LIGHTS };

  ComputerscareTextEditorState sequenceEditorStates[MAX_POLY_CHANNELS];
  ComputerscareTextEditorState channelsEditorState;
  dsp::PulseGenerator tokenMovePulses[MAX_POLY_CHANNELS];
  dsp::PulseGenerator lineCyclePulses[MAX_POLY_CHANNELS];
  dsp::PulseGenerator wrapPulses[MAX_POLY_CHANNELS];
  dsp::PulseGenerator clockOutputPulses[MAX_POLY_CHANNELS];
  dsp::SchmittTrigger externalClockTriggers[4];
  computerscare::blunch::ClockPhase externalClockPhases[4];
  std::atomic<unsigned> manualResets{0};
  dsp::SchmittTrigger resetBlockTrigger;
  dsp::SchmittTrigger resetLineTrigger;
  dsp::SchmittTrigger resetSequenceTrigger;
  dsp::SchmittTrigger runInputTriggers[MAX_POLY_CHANNELS];
  dsp::Timer resetClockIgnoreTimer;
  BlunchSequencerRuntime sequencers[MAX_POLY_CHANNELS];
  bool syntaxError = false;
  int selectedLine = 0;
  bool selectedLineDirty = false;
  bool randomizeCursorRestorePending = false;
  int randomizeCursorRestoreLine = 0;
  bool randomizeCursorRestoreAtEnd = false;
  // GUI edits, render reads, patch serialization, and engine activation share
  // one model. The engine only tries this lock: it never waits on GUI work.
  mutable std::recursive_mutex stateMutex;
  using StateGuard = std::lock_guard<std::recursive_mutex>;
  double deferredSampleTime = 0.;  // Audio-thread-owned elapsed time.
  float outputSampleTime = 0.f;
  int lastClockOutputMode = 0;
  bool allowSeedGrace = false;
  bool resolvingProbabilitySkips = false;
  int syncSource = -1;  // Free, or a zero-based leader channel.
  int syncEvent = 1;    // Block, Line, Page.
  int syncRestart = 1;  // Current block, current line, page beginning.
  unsigned boundaryEvents[MAX_POLY_CHANNELS] = {};

  std::string syncLabel() const {
    if (syncSource < 0) return "Free";
    const char* names[] = {"EOB", "EOL", "EOP"};
    return "Ch " + std::to_string(syncSource + 1) + " " + names[syncEvent];
  }

  struct StagedLine {
    std::string text;
    blunch::language::ClockUnit unit = blunch::language::ClockUnit::Unknown;
    std::vector<BlunchProgramStep> program;
  };
  struct PendingFormula {
    std::map<int, StagedLine> lines;
    int line =
        -1;  // Explicit line submission jumps here; page submission does not.
    bool page = false;
  };
  PendingFormula pendingFormulas[MAX_POLY_CHANNELS];
  std::map<int, StagedLine> compiledRunning[MAX_POLY_CHANNELS];
  uint64_t compiledLineCount = 0;
  void prepareRunningLine(int ch, int line, const std::string& text,
                          blunch::language::ClockUnit unit) {
    StagedLine cached;
    cached.text = text;
    cached.unit = unit;
    cached.program.clear();
    if (!isBlankLine(text) &&
        !parseLineProgram(line, 0, text, cached.program, unit))
      return;
    compiledRunning[ch][line] = std::move(cached);
  }
  void prepareRunningPage(int ch) {
    compiledRunning[ch].clear();
    for (const auto& entry : runningLineTexts[ch]) {
      auto found = runningLineUnits[ch].find(entry.first);
      prepareRunningLine(ch, entry.first, entry.second,
                         found == runningLineUnits[ch].end() ? defaultNumberUnit
                                                             : found->second);
    }
  }
  std::map<int, std::string> runningLineTexts[MAX_POLY_CHANNELS];
  std::map<int, blunch::language::ClockUnit>
      runningLineUnits[MAX_POLY_CHANNELS];
  enum FormulaLayer { DRAFT, NEXT, NOW };
  FormulaLayer formulaLayer = DRAFT;
  bool peekNow = false;
  ComputerscareTextEditorState layerEditorState;
  int pageSubmitCount = 0, lastPageSubmitCount = 0;
  PendingFormula& pendingEdit() {
    return pendingFormulas[activeContextChannel()];
  }
  FormulaLayer visibleLayer() const { return peekNow ? NOW : formulaLayer; }
  static const char* layerName(FormulaLayer layer) {
    return layer == DRAFT ? "Draft" : layer == NEXT ? "Next" : "Now";
  }
  std::string lineVersion(int ch, int line, FormulaLayer layer) const {
    if (layer == DRAFT)
      return getLineInfo(sequenceEditorStates[ch].text, line).text;
    if (layer == NEXT) {
      auto staged = pendingFormulas[ch].lines.find(line);
      if (staged != pendingFormulas[ch].lines.end()) return staged->second.text;
    }
    auto active = runningLineTexts[ch].find(line);
    return active == runningLineTexts[ch].end() ? "" : active->second;
  }
  int layerLineCount(int ch) const {
    int count = getLineCount(sequenceEditorStates[ch].text);
    if (!runningLineTexts[ch].empty())
      count = std::max(count, runningLineTexts[ch].rbegin()->first + 1);
    if (!pendingFormulas[ch].lines.empty())
      count = std::max(count, pendingFormulas[ch].lines.rbegin()->first + 1);
    return count;
  }
  std::string layerPage(int ch, FormulaLayer layer) const {
    std::string page;
    for (int line = 0; line < layerLineCount(ch); ++line) {
      if (line) page += "\n";
      page += lineVersion(ch, line, layer);
    }
    return page;
  }
  bool lineHasDraft(int ch, int line) const {
    return lineVersion(ch, line, DRAFT) != lineVersion(ch, line, NEXT);
  }
  bool channelHasDraft(int ch) const {
    for (int line = 0; line < layerLineCount(ch); ++line)
      if (lineHasDraft(ch, line)) return true;
    return false;
  }
  bool channelHasNext(int ch) const {
    return !pendingFormulas[ch].lines.empty();
  }
  bool channelHasPendingFormula(int ch) const {
    return channelHasDraft(ch) || channelHasNext(ch);
  }
  void setFormulaLayer(FormulaLayer layer) {
    StateGuard guard(stateMutex);
    const auto& before = visibleLayer() == DRAFT
                             ? (showingChannelsView() ? channelsEditorState
                                                      : sequenceEditorState())
                             : layerEditorState;
    int offset = std::min(before.cursor, int(before.text.size()));
    int row = int(
        std::count(before.text.begin(), before.text.begin() + offset, '\n'));
    int column = offset - getLineInfo(before.text, row).begin;
    formulaLayer = layer;
    auto& after = visibleEditorState();
    auto info = getLineInfo(after.text, row);
    after.cursor = info.begin + std::min(column, int(info.text.size()));
    after.selection = after.cursor;
    editorViewDirty = true;
  }
  bool handleLayerKey(int key, int mods, int action) {
    StateGuard guard(stateMutex);
    if (key == GLFW_KEY_F7) {
      if (action == GLFW_PRESS) {
        peekNow = false;
        setFormulaLayer(FormulaLayer((formulaLayer + 1) % 3));
      }
      return true;
    }
    if (key == GLFW_KEY_ENTER && (mods & RACK_MOD_CTRL) &&
        (mods & GLFW_MOD_SHIFT)) {
      if (action == GLFW_PRESS) ++pageSubmitCount;
      return true;
    }
    return false;
  }
  void refreshLayerEditorState() {
    if (visibleLayer() == DRAFT) return;
    std::string projection;
    if (showingChannelsView()) {
      for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch) {
        if (ch) projection += "\n";
        projection += lineVersion(ch, channelOverviewLine(ch), visibleLayer());
      }
    } else
      projection = layerPage(focusedChannel, visibleLayer());
    if (layerEditorState.text != projection) {
      layerEditorState.text = projection;
      layerEditorState.dirty = true;
      editorViewDirty = true;
    }
    layerEditorState.cursor =
        std::min(layerEditorState.cursor, int(projection.size()));
    layerEditorState.selection =
        std::min(layerEditorState.selection, int(projection.size()));
  }
  int errorLine = -1;
  int errorLineRevertLine = -1;
  std::string errorLineRevertText;
  std::string checkedFocusedLineText;
  int lastSubmitCount = 0;
  int lastCancelCount = 0;
  int lastOpenCount = 0;
  int lastStopCount = 0;
  int lastHardStopCount = 0;
  int lastRunToggleCount = 0;
  int lastStartAllCount = 0;
  bool startAllRequested = false;
  computerscare::blunch::ControlSelection controlSelection;
  std::atomic<unsigned> controlToggleRequests{0}, controlResetRequests{0},
      controlStopRequests{0};
  int lastSwitchViewCount = 0;
  int lastNavigateChannelCount = 0;
  int lastNavigateChannelForwardCount = 0;
  int lastNavigateChannelBackwardCount = 0;
  BlunchEditorViewMode editorViewMode = BlunchEditorViewMode::Sequence;
  int focusedChannel = 0;
  int playbackChannel = 0;
  int channelsCursorChannel = 0;
  int forcedChannelsCursorChannel = -1;
  bool editorViewDirty = true;
  bool lastRunHigh = true;
  bool rememberedRunning[MAX_POLY_CHANNELS] = {
      true, true, true, true, true, true, true, true,
      true, true, true, true, true, true, true, true};
  bool runInputLatched[MAX_POLY_CHANNELS] = {true, true, true, true, true, true,
                                             true, true, true, true, true, true,
                                             true, true, true, true};
  bool resetClockIgnoreActive = false;
  bool externalClockHigh[4] = {false, false, false, false};
  float width = MIN_WIDTH;
  bool compactUi = false;
  bool editorLineWrapping = true;
  bool editorFitLines = true;
  int editorTheme = 0;
  int runInputMode = 0;
  blunch::language::ClockUnit defaultNumberUnit =
      blunch::language::ClockUnit::Bpm;
  int playbackDisplayStyle = 1;
  bool playbackBars = true;

  int clampChannel(int channel) const {
    return std::max(0, std::min(channel, MAX_POLY_CHANNELS - 1));
  }

  int activeContextChannel() const {
    return blunchProcessingChannel >= 0 ? clampChannel(blunchProcessingChannel)
                                        : clampChannel(focusedChannel);
  }

  BlunchSequencerRuntime& activeSequencer() {
    return sequencerForChannel(activeContextChannel());
  }

  const BlunchSequencerRuntime& activeSequencer() const {
    return sequencerForChannel(activeContextChannel());
  }

  float requestedSeedValue() {
    return computerscare::blunch::seedWithCv(
        params[SEED_PARAM].getValue(), inputs[SEED_CV_INPUT].getVoltage());
  }

  float seedValue() {
    const auto& seq = activeSequencer();
    return seq.seedLatched ? seq.latchedSeed : requestedSeedValue();
  }

  bool seededRandomEnabled() {
    const auto& seq = activeSequencer();
    if (seq.activeProgramIndex >= 0 &&
        seq.activeProgramIndex < int(seq.activeProgram.size())) {
      auto mode = seq.activeProgram[seq.activeProgramIndex].randomMode;
      if (mode == blunch::language::RandomMode::AlwaysSeeded) return true;
      if (mode == blunch::language::RandomMode::AlwaysRandom) return false;
    }
    return computerscare::blunch::usesSeed(seedValue());
  }

  BlunchSequencerRuntime& sequencerForChannel(int channel) {
    return sequencers[clampChannel(channel)];
  }

  const BlunchSequencerRuntime& sequencerForChannel(int channel) const {
    return sequencers[clampChannel(channel)];
  }

  ComputerscareTextEditorState& sequenceEditorState() {
    return sequenceEditorStates[activeContextChannel()];
  }

  const ComputerscareTextEditorState& sequenceEditorState() const {
    return sequenceEditorStates[activeContextChannel()];
  }

  bool showingSequenceView() const {
    return editorViewMode == BlunchEditorViewMode::Sequence;
  }

  bool showingChannelsView() const {
    return editorViewMode == BlunchEditorViewMode::Channels;
  }

  bool autoLineAdvanceEnabled() {
    return (int)std::round(params[AUTO_ADVANCE_PARAM].getValue()) == 1;
  }

  bool channelPlaying(int channel) {
    channel = clampChannel(channel);
    return channel < selectedOutputChannelCount() &&
           params[RUN_PARAM].getValue() > .5f &&
           sequencerForChannel(channel).running && channelHasFormula(channel) &&
           runInputAllowsChannel(runInputChannelCount(), channel);
  }
  bool channelsEditorEditingEnabled(int channel = -1) {
    channel = clampChannel(channel < 0 ? channelsCursorChannel : channel);
    return blunchChannelsRowEditable(
        channelPlaying(channel), sequenceEditorStates[channel].text,
        int(std::round(params[AUTO_ADVANCE_PARAM].getValue())) == 0);
  }
  int channelOverviewLine(int channel) {
    channel = clampChannel(channel);
    return blunchChannelsSourceLine(sequenceEditorStates[channel].text,
                                    sequencerForChannel(channel).activeLine,
                                    sequenceEditorStates[channel].cursor,
                                    channelPlaying(channel));
  }

  enum WaitMode {
    WAIT_IMMEDIATE,
    WAIT_CLOCK,
    WAIT_BLOCK,
    WAIT_LINE,
    WAIT_PAGE,
    WAIT_EXTERNAL_W,
    WAIT_EXTERNAL_X,
    WAIT_EXTERNAL_Y,
    WAIT_EXTERNAL_Z,
    WAIT_NEXT_VISIT
  };

  enum WaitBoundary {
    WAIT_BOUNDARY_CLOCK,
    WAIT_BOUNDARY_BLOCK,
    WAIT_BOUNDARY_LINE,
    WAIT_BOUNDARY_PAGE
  };

  WaitMode waitMode() {
    return (WaitMode)std::max(
        0, std::min((int)std::round(params[WAIT_MODE_PARAM].getValue()),
                    BLUNCH_WAIT_MODE_COUNT - 1));
  }

  ComputerscareTextEditorState& visibleEditorState() {
    if (visibleLayer() != DRAFT) {
      refreshLayerEditorState();
      return layerEditorState;
    }
    return showingChannelsView() ? channelsEditorState : sequenceEditorState();
  }

  bool commitLineForChannel(int channel, int line, bool resetPhase) {
    StateGuard guard(stateMutex);
    int previousFocusedChannel = focusedChannel;
    focusedChannel = std::max(0, std::min(channel, MAX_POLY_CHANNELS - 1));
    bool committed = commitLine(line, resetPhase);
    focusedChannel = previousFocusedChannel;
    return committed;
  }

  void refreshChannelsEditorState(bool preserveCursor = false) {
    StateGuard guard(stateMutex);
    BlunchAllViewTextPosition cursorPosition;
    BlunchAllViewTextPosition selectionPosition;
    if (preserveCursor) {
      cursorPosition = getAllViewTextPositionForOffset(
          channelsEditorState.text, channelsEditorState.cursor);
      selectionPosition = getAllViewTextPositionForOffset(
          channelsEditorState.text, channelsEditorState.selection);
    }

    const std::string* sourceTexts[MAX_POLY_CHANNELS];
    bool playing[MAX_POLY_CHANNELS];
    int cursors[MAX_POLY_CHANNELS];
    for (int i = 0; i < MAX_POLY_CHANNELS; ++i) {
      sourceTexts[i] = &sequenceEditorStates[i].text;
      playing[i] = channelPlaying(i);
      cursors[i] = sequenceEditorStates[i].cursor;
    }
    std::string nextText = buildBlunchChannelsViewText(
        sequencers, MAX_POLY_CHANNELS, sourceTexts, playing, cursors,
        int(std::round(params[AUTO_ADVANCE_PARAM].getValue())) == 0);
    bool textChanged = channelsEditorState.text != nextText;
    if (textChanged) {
      channelsEditorState.text = nextText;
      channelsEditorState.dirty = true;
    }
    int channelLine =
        std::max(0, std::min(channelsCursorChannel, MAX_POLY_CHANNELS - 1));
    BlunchLineInfo channelLineInfo =
        getLineInfo(channelsEditorState.text, channelLine);
    if (preserveCursor) {
      channelsEditorState.cursor = getOffsetForAllViewTextPosition(
          channelsEditorState.text, cursorPosition);
      channelsEditorState.selection = getOffsetForAllViewTextPosition(
          channelsEditorState.text, selectionPosition);
    } else {
      channelsEditorState.cursor = channelLineInfo.begin;
      channelsEditorState.selection = channelsEditorState.cursor;
    }
    if (!preserveCursor || textChanged) {
      editorViewDirty = true;
    }
  }

  void switchEditorView() {
    if (showingChannelsView()) {
      openFocusedChannelEditPage();
      return;
    }
    editorViewMode = switchBlunchEditorView(editorViewMode);
    editorViewDirty = true;
    if (showingChannelsView()) {
      channelsCursorChannel =
          std::max(0, std::min(focusedChannel, MAX_POLY_CHANNELS - 1));
      refreshChannelsEditorState();
    }
  }

  void openFocusedChannelEditPage() {
    int previousFocusedChannel = focusedChannel;
    focusedChannel =
        std::max(0, std::min(channelsCursorChannel, MAX_POLY_CHANNELS - 1));
    if (focusedChannel != previousFocusedChannel) {
      clearSyntaxError();
      checkedFocusedLineText.clear();
      randomizeCursorRestorePending = false;
    }
    selectedLine = channelOverviewLine(focusedChannel);
    selectedLineDirty = true;
    editorViewMode = BlunchEditorViewMode::Sequence;
    editorViewDirty = true;
  }

  void navigateFocusedChannel(int direction) {
    int previousFocusedChannel = focusedChannel;
    focusedChannel =
        (focusedChannel + direction + MAX_POLY_CHANNELS) % MAX_POLY_CHANNELS;
    if (focusedChannel != previousFocusedChannel) {
      clearSyntaxError();
      checkedFocusedLineText.clear();
      randomizeCursorRestorePending = false;
    }
    selectedLine = channelOverviewLine(focusedChannel);
    selectedLineDirty = true;
    editorViewMode = BlunchEditorViewMode::Sequence;
    editorViewDirty = true;
  }

  void returnToChannelsView() {
    channelsCursorChannel =
        std::max(0, std::min(focusedChannel, MAX_POLY_CHANNELS - 1));
    forcedChannelsCursorChannel = channelsCursorChannel;
    editorViewMode = BlunchEditorViewMode::Channels;
    editorViewDirty = true;
    refreshChannelsEditorState();
  }

  unsigned transportTargets() const {
    return showingChannelsView() ? controlSelection.targets()
                                 : (1u << focusedChannel);
  }
  bool playFromLine(int line) {
    line = clamp(line, 0,
                 std::max(0, getLineCount(sequenceEditorState().text) - 1));
    if (!executePage(line)) return false;
    // Explicit Play is immediate; Wait belongs to staging, not transport.
    commitPendingLine(true);
    startSequencer(focusedChannel);
    return true;
  }
  void playSelection() {
    int previous = focusedChannel;
    unsigned targets = transportTargets();
    if (params[RUN_PARAM].getValue() <= .5f)
      for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch) stopSequencer(ch, true);
    for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch)
      if (targets & (1u << ch)) {
        focusedChannel = ch;
        playFromLine(showingChannelsView() ? channelOverviewLine(ch)
                                           : selectedLine);
      }
    focusedChannel = previous;
    refreshChannelsEditorState();
  }

  void focusControlRow() {
    channelsCursorChannel = controlSelection.focus;
    forcedChannelsCursorChannel = channelsCursorChannel;
    refreshChannelsEditorState();
    channelsEditorState.dirty = true;
  }

  void processControlRequests() {
    unsigned toggle = controlToggleRequests.exchange(0);
    unsigned reset = controlResetRequests.exchange(0);
    unsigned stop = controlStopRequests.exchange(0);
    if (!(toggle | reset | stop)) return;
    bool allRunning = params[RUN_PARAM].getValue() > .5f;
    for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch)
      if (toggle & (1u << ch))
        allRunning &=
            sequencers[ch].running && !sequencers[ch].activeProgram.empty();
    if (toggle && !allRunning && params[RUN_PARAM].getValue() <= .5f) {
      // Starting a selection from master stop must not restart other channels.
      for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch) stopSequencer(ch, true);
    }
    int previous = blunchProcessingChannel;
    for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch) {
      unsigned bit = 1u << ch;
      if (!((toggle | reset | stop) & bit)) continue;
      blunchProcessingChannel = ch;
      if (toggle & bit) {
        if (allRunning)
          stopSequencer(ch, true);
        else {
          if (sequencers[ch].activeProgram.empty()) {
            resetActiveSequence(true);
          } else {
            // Stop clears the current highlight and the scheduled start tick.
            // Restore both before running, just as submitting a line does.
            applyActiveProgramStep(sequencers[ch]);
          }
          if (!sequencers[ch].activeProgram.empty()) startSequencer(ch);
        }
      }
      if (reset & bit) {
        bool running = sequencers[ch].running;
        resetActiveSequence(true);
        sequencers[ch].running = running;
        clockOutputPulses[ch].reset();
        sequencers[ch].activeClockOutputHigh = false;
        sequencers[ch].activeClockDisplayPulse = 0.f;
      }
      if (stop & bit) stopSequencer(ch, true);
    }
    blunchProcessingChannel = previous;
  }

  void stopSequencer(int channel, bool rememberStopped = false) {
    StateGuard guard(stateMutex);
    channel = clampChannel(channel);
    BlunchSequencerRuntime& seq = sequencerForChannel(channel);
    seq.stopPlayback();
    if (rememberStopped) {
      rememberedRunning[channel] = false;
    }
    clockOutputPulses[channel].reset();
  }

  void stopAllSequencersRememberingRunning() {
    for (int channel = 0; channel < MAX_POLY_CHANNELS; channel++) {
      rememberedRunning[channel] = sequencers[channel].running;
      stopSequencer(channel);
    }
  }

  bool applyChangesBeforeStart() {
    int channel = activeContextChannel();
    if (!channelHasPendingFormula(channel)) return true;
    if (!executePage()) return false;
    // Explicit master start bypasses Wait. Latest valid Draft replaces Next.
    commitPendingLine(true);
    return true;
  }

  void restartRememberedSequencers() {
    int previousProcessingChannel = blunchProcessingChannel;
    for (int channel = 0; channel < MAX_POLY_CHANNELS; channel++) {
      blunchProcessingChannel = channel;
      BlunchSequencerRuntime& channelSequencer = sequencers[channel];
      bool changed = channelHasPendingFormula(channel);
      bool valid = applyChangesBeforeStart();
      channelSequencer.running = valid && rememberedRunning[channel] &&
                                 !channelSequencer.activeProgram.empty();
      if (channelSequencer.running && !changed) {
        channelSequencer.repeatSequenceVisits.clear();
        resetSeededRandomSerials(channelSequencer);
        applyActiveProgramStep(channelSequencer);
      }
    }
    blunchProcessingChannel = previousProcessingChannel;
    refreshChannelsEditorState(true);
    editorViewDirty = true;
  }

  void startSequencer(int channel) {
    StateGuard guard(stateMutex);
    channel = std::max(0, std::min(channel, MAX_POLY_CHANNELS - 1));
    playbackChannel = channel;
    if (sequencerForChannel(channel).activeProgram.empty() &&
        channelHasNext(channel)) {
      int previous = blunchProcessingChannel;
      blunchProcessingChannel = channel;
      commitPendingLine(true);
      blunchProcessingChannel = previous;
    }
    rememberedRunning[channel] = true;
    sequencerForChannel(channel).running = true;
    params[RUN_PARAM].setValue(1.f);
  }

  bool channelHasFormula(int channel) const {
    return !sequencerForChannel(channel).activeProgram.empty();
  }

  int automaticOutputChannelCount() const {
    int count = 1;
    for (int channel = 0; channel < MAX_POLY_CHANNELS; channel++) {
      if (channelHasFormula(channel)) {
        count = channel + 1;
      }
    }
    return count;
  }

  int selectedOutputChannelCount() {
    int knobValue = (int)std::round(params[POLY_CHANNELS_PARAM].getValue());
    if (knobValue <= 0) {
      return automaticOutputChannelCount();
    }
    return std::max(1, std::min(knobValue, MAX_POLY_CHANNELS));
  }

  bool channelLabelIsActive(int channel) {
    return channel >= 0 && channel < selectedOutputChannelCount();
  }

  int advanceModeExternalClock(int paramId) {
    int mode = std::max(0, std::min((int)std::round(params[paramId].getValue()),
                                    BLUNCH_ADVANCE_MODE_COUNT - 1));
    if (mode < 2) {
      return -1;
    }
    return mode - 2;
  }

  void toggleRunParam() {
    params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);
  }

  int runInputChannelCount() { return processingTiming.runChannels; }

  bool runInputControlsChannel(int inputChannels, int channel) const {
    return inputChannels == 1 || channel < inputChannels;
  }

  int runInputChannelForOutput(int inputChannels, int channel) const {
    return inputChannels == 1 ? 0 : channel;
  }

  void updateRunInputState(bool masterRunHigh) {
    int inputChannels = runInputChannelCount();
    for (int channel = 0; channel < MAX_POLY_CHANNELS; channel++) {
      if (!runInputControlsChannel(inputChannels, channel)) {
        continue;
      }
      bool triggered = processingTiming.runEdges & (1u << channel);
      if (masterRunHigh && runInputMode == 1 && triggered) {
        runInputLatched[channel] = !runInputLatched[channel];
      }
    }
  }

  bool runInputAllowsChannel(int inputChannels, int channel) {
    if (inputChannels == 0) {
      return true;
    }
    if (!runInputControlsChannel(inputChannels, channel)) {
      return false;
    }
    if (runInputMode == 1) {
      return runInputLatched[channel];
    }
    return processingTiming.runHigh & (1u << channel);
  }

  void triggerTokenMovePulse() {
    boundaryEvents[activeContextChannel()] |= 1u;
    tokenMovePulses[activeContextChannel()].trigger(1e-3f);
  }

  void triggerLineCyclePulse() {
    boundaryEvents[activeContextChannel()] |= 2u;
    lineCyclePulses[activeContextChannel()].trigger(1e-3f);
  }

  void triggerWrapPulse() {
    boundaryEvents[activeContextChannel()] |= 4u;
    wrapPulses[activeContextChannel()].trigger(1e-3f);
  }

  ComputerscareBlunch() {
    config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
    polyChannels = 1;
    configParam<BlunchSpeedOfTimeParamQuantity>(SPEED_OF_TIME_PARAM, -5.f, 5.f,
                                                0.f, "Speed of time");
    configSwitch(POLY_CHANNELS_PARAM, 0.f, 16.f, 0.f, "Poly Channels",
                 polyChannelLabels(true));
    configSwitch<BlunchAdvanceModeParamQuantity>(
        AUTO_ADVANCE_PARAM, 0.f, BLUNCH_ADVANCE_MODE_COUNT - 1, 1.f,
        "Line advance",
        {"Off", "Automatic", "External W", "External X", "External Y",
         "External Z"});
    configSwitch<BlunchAdvanceModeParamQuantity>(
        AUTO_BLOCK_ADVANCE_PARAM, 0.f, BLUNCH_ADVANCE_MODE_COUNT - 1, 1.f,
        "Block advance",
        {"Off", "Automatic", "External W", "External X", "External Y",
         "External Z"});
    configSwitch(RUN_PARAM, 0.f, 1.f, 1.f, "Run", {"Stopped", "Running"});
    configParam<BlunchSeedParamQuantity>(SEED_PARAM, 0.f, 10.f, 0.f, "Seed");
    configSwitch<BlunchWaitModeParamQuantity>(
        WAIT_MODE_PARAM, 0.f, BLUNCH_WAIT_MODE_COUNT - 1,
        float(WAIT_NEXT_VISIT), "Wait mode",
        {"Immediate", "Clock", "Block", "Line", "Page", "External W",
         "External X", "External Y", "External Z", "Next visit"});
    configSwitch(CLOCK_OUTPUT_MODE_PARAM, 0.f, 1.f, 0.f, "Clock output",
                 {"Trigger", "Gate"});
    configSwitch(LIVE_APPLY_PARAM, 0.f, 1.f, 1.f, "Auto-stage valid edits",
                 {"Manual", "While typing"});
    getParamQuantity(LIVE_APPLY_PARAM)->randomizeEnabled = false;
    configSwitch(LINE_SCAN_PARAM, 0, 4, 0, "Line scan",
                 {"Off", "W", "X", "Y", "Z"});
    configSwitch(BLOCK_SCAN_PARAM, 0, 4, 0, "Block scan",
                 {"Off", "W", "X", "Y", "Z"});
    getParamQuantity(LINE_SCAN_PARAM)->randomizeEnabled = false;
    getParamQuantity(BLOCK_SCAN_PARAM)->randomizeEnabled = false;
    configParam<BlunchGateLengthParamQuantity>(GATE_LENGTH_PARAM, -10.f, 100.f,
                                               50.f, "Gate length");
    getParamQuantity(CLOCK_OUTPUT_MODE_PARAM)->randomizeEnabled = false;
    getParamQuantity(GATE_LENGTH_PARAM)->randomizeEnabled = false;
    configParam(EDITOR_LINE_HEIGHT_PARAM, -.5f, 1.f, 0.f, "Editor line height",
                "%", 0.f, 100.f);
    configParam(EDITOR_FONT_SIZE_PARAM, 8.f, 24.f, 14.f, "Editor font size");
    configParam(EDITOR_FONT_WIDTH_PARAM, -0.35f, 0.75f, 0.f,
                "Editor font width");
    configParam(EDITOR_FONT_HEIGHT_PARAM, -0.35f - BLUNCH_FONT_HEIGHT_BASE,
                0.75f - BLUNCH_FONT_HEIGHT_BASE, 0.f, "Editor font height");
    configParam(EDITOR_LETTER_SPACING_PARAM, -2.f, 4.f, 0.f,
                "Editor letter spacing");
    getParamQuantity(SPEED_OF_TIME_PARAM)->randomizeEnabled = false;
    getParamQuantity(POLY_CHANNELS_PARAM)->randomizeEnabled = false;
    getParamQuantity(AUTO_ADVANCE_PARAM)->randomizeEnabled = false;
    getParamQuantity(AUTO_BLOCK_ADVANCE_PARAM)->randomizeEnabled = false;
    getParamQuantity(RUN_PARAM)->randomizeEnabled = false;
    getParamQuantity(SEED_PARAM)->randomizeEnabled = false;
    getParamQuantity(WAIT_MODE_PARAM)->randomizeEnabled = false;
    getParamQuantity(EDITOR_LINE_HEIGHT_PARAM)->randomizeEnabled = false;
    getParamQuantity(EDITOR_FONT_SIZE_PARAM)->randomizeEnabled = false;
    getParamQuantity(EDITOR_FONT_WIDTH_PARAM)->randomizeEnabled = false;
    getParamQuantity(EDITOR_FONT_HEIGHT_PARAM)->randomizeEnabled = false;
    getParamQuantity(EDITOR_LETTER_SPACING_PARAM)->randomizeEnabled = false;
    configInput(ADVANCE_TOKEN_INPUT, "Legacy advance token");
    configInput(ADVANCE_LINE_INPUT, "Legacy advance line");
    configInput(RESET_BLOCK_INPUT, "Reset Block");
    configInput(RESET_LINE_INPUT, "Reset Line");
    configInput(RESET_SEQUENCE_INPUT, "Reset Page");
    configInput(RUN_INPUT, "Run");
    configInput(GATE_LENGTH_CV_INPUT, "Gate length (10 V = 100%)");
    configInput(TIME_CV_INPUT, "Time CV (1 V/oct)");
    configInput(SEED_CV_INPUT, "Seed CV");
    configInput(EXTERNAL_CLOCK_W_INPUT, "External W (clock / scan)");
    configInput(EXTERNAL_CLOCK_X_INPUT, "External X (clock / scan)");
    configInput(EXTERNAL_CLOCK_Y_INPUT, "External Y (clock / scan)");
    configInput(EXTERNAL_CLOCK_Z_INPUT, "External Z (clock / scan)");
    configOutput(PHASE_OUTPUT, "Clock phase (0–10 V, polyphonic)");
    configOutput(CLOCK_OUTPUT, "Clock");
    configOutput(EOC1_OUTPUT, "End of Block");
    configOutput(EOC2_OUTPUT, "End of Line");
    configOutput(EOC3_OUTPUT, "End of Page");
    for (int channel = 0; channel < MAX_POLY_CHANNELS; channel++) {
      sequencers[channel].activeClockSpec.bpm = CLOCK_BPM;
      sequencers[channel].activeClockSpec.hz = CLOCK_HZ;
      sequencers[channel].activeClockSpec.periodSeconds = 1.f / CLOCK_HZ;
    }
    sequenceEditorStates[0].text = generateRandomProgram(true);
    if (sequenceEditorStates[0].text.empty())
      sequenceEditorStates[0].text = "120bpm";
    commitLine(0, true);
  }

  void processSequencerChannel(int channel, float scaledSampleTime,
                               const bool externalClockEdges[4],
                               bool channelRunHigh, bool resetBlockPressed,
                               bool resetLinePressed, bool resetSequencePressed,
                               bool advanceLinePressed,
                               bool advanceTokenPressed) {
    channel = clampChannel(channel);
    int previousProcessingChannel = blunchProcessingChannel;
    blunchProcessingChannel = channel;
    BlunchSequencerRuntime& seq = activeSequencer();
    if (channelHasNext(channel) &&
        (waitMode() == WAIT_IMMEDIATE ||
         (seq.activeProgram.empty() && channelRunHigh)))
      commitPendingLine(true);
    if (seq.activeProgram.empty()) {
      seq.clockHigh = false;
      seq.activeClockOutputHigh = false;
      seq.activeClockDisplayPulse = 0.f;
      seq.activeExternalTimingDisplayPulse = 0.f;
      seq.clockStartLowSamples = 0;
      seq.clockStartHighPending = false;
      clockOutputPulses[channel].reset();
      blunchProcessingChannel = previousProcessingChannel;
      return;
    }
    bool resetRequested =
        resetBlockPressed || resetLinePressed || resetSequencePressed;
    if (!channelRunHigh || !seq.running || resetRequested)
      clockOutputPulses[channel].reset();
    if (seq.seedGraceRemaining > 0.f && !resetRequested) {
      if (channelRunHigh && seq.running) {
        // Real seconds, independent of Time CV. Let an EOB/EOL/EOP-clocked
        // sequencer propagate its new Seed CV before the first random draw.
        seq.seedGraceElapsed += scaledSampleTime;
        seq.seedGraceRemaining =
            std::max(0.f, seq.seedGraceRemaining - outputSampleTime);
        if (seq.seedGraceRemaining == 0.f) {
          applyActiveProgramStep(seq);
          seq.seedGraceClockCatchup = seq.seedGraceElapsed;
          // Sampling is delayed; the musical boundary is not. Keep the
          // elapsed grace time and boundary overshoot in the new pattern.
          seq.activeProgramElapsedSeconds +=
              seq.seedGraceProgramCarry + seq.seedGraceElapsed;
          seq.activeTotalDurationElapsedSeconds +=
              seq.seedGraceTotalCarry + seq.seedGraceElapsed;
        }
      }
      blunchProcessingChannel = previousProcessingChannel;
      return;
    }
    allowSeedGrace = channelRunHigh && seq.running && !resetRequested;
    int activeExternalClock = activeExternalClockInput(seq);
    int activeRepeatClock = activeRepeatExternalClockInput(seq);
    int activeTotalTickClock = activeTotalDurationExternalClockInput(seq);
    bool running = channelRunHigh && seq.running;
    bool previousClockHigh = seq.clockHigh;
    if (running) {
      bool choiceExpired = false;
      if (seq.nestedChoiceExternalClock >= 0 && seq.nestedChoiceTicks > 0 &&
          externalClockEdges[seq.nestedChoiceExternalClock]) {
        choiceExpired = --seq.nestedChoiceTicks == 0;
        if (choiceExpired) seq.nestedChoiceExternalClock = -1;
      }
      if (seq.nestedChoiceSeconds > 0.f) {
        seq.nestedChoiceSeconds =
            std::max(0.f, seq.nestedChoiceSeconds - scaledSampleTime);
        choiceExpired |= seq.nestedChoiceSeconds == 0.f;
      }
      if (choiceExpired) {
        const auto& current = seq.activeProgram[seq.activeProgramIndex];
        if (!current.baseHasTotalDurationGroup && !current.baseHasDuration)
          advanceActiveProgramBeat(seq, false);
        else {
          refreshActiveClockSpecForStep(seq);
          blunch::sequencer::syncActiveHighlightFromStep(seq);
        }
      }
      if (activeExternalClock >= 0) {
        if (!advanceActiveTotalDuration(seq, scaledSampleTime)) {
          advanceActiveProgramDuration(seq, scaledSampleTime);
        }
        activeExternalClock = activeExternalClockInput(seq);
        activeRepeatClock = activeRepeatExternalClockInput(seq);
        activeTotalTickClock = activeTotalDurationExternalClockInput(seq);
        seq.activeClockRamp =
            activeExternalClock >= 0
                ? (externalClockHigh[activeExternalClock] ? 1.f : 0.f)
                : seq.clockPhase;
      } else {
        seq.clockPhase += scaledSampleTime * seq.activeClockSpec.hz;
        while (seq.clockPhase >= 1.f) {
          seq.clockPhase -= 1.f;
          if (activeRepeatClock < 0) {
            advanceActiveProgramBeat(seq, activeTotalTickClock < 0);
            activeRepeatClock = activeRepeatExternalClockInput(seq);
            activeTotalTickClock = activeTotalDurationExternalClockInput(seq);
          }
        }
        if (!advanceActiveTotalDuration(seq, scaledSampleTime)) {
          advanceActiveProgramDuration(seq, scaledSampleTime);
        }
        activeExternalClock = activeExternalClockInput(seq);
        activeRepeatClock = activeRepeatExternalClockInput(seq);
        activeTotalTickClock = activeTotalDurationExternalClockInput(seq);
        seq.activeClockRamp = seq.clockPhase;
      }
      seq.clockHigh = nextClockGateHigh(seq);
    } else {
      seq.activeClockRamp =
          activeExternalClock >= 0
              ? (externalClockHigh[activeExternalClock] ? 1.f : 0.f)
              : seq.clockPhase;
      seq.clockHigh = false;
    }
    if (seq.seedGraceRemaining > 0.f) seq.clockHigh = false;
    bool outputClockHigh = activeExternalClock >= 0
                               ? externalClockHigh[activeExternalClock]
                               : seq.clockHigh;
    bool outputClockTriggered = activeExternalClock >= 0
                                    ? externalClockEdges[activeExternalClock]
                                    : (!previousClockHigh && outputClockHigh);
    bool externalTimingClockTriggered =
        (activeRepeatClock >= 0 && externalClockEdges[activeRepeatClock]) ||
        (activeTotalTickClock >= 0 && externalClockEdges[activeTotalTickClock]);
    bool resetPressed =
        resetBlockPressed || resetLinePressed || resetSequencePressed;
    bool pendingActivated = false;
    if (running && !resetPressed) {
      for (int i = 0; i < 4; i++) {
        if (externalClockEdges[i] &&
            activatePendingLineAtExternalClock(i, true)) {
          activeExternalClock = activeExternalClockInput(seq);
          activeRepeatClock = activeRepeatExternalClockInput(seq);
          activeTotalTickClock = activeTotalDurationExternalClockInput(seq);
          pendingActivated = true;
          break;
        }
      }
    }
    if (pendingActivated) {
      outputClockHigh = activeExternalClock >= 0
                            ? externalClockHigh[activeExternalClock]
                            : seq.clockHigh;
      outputClockTriggered = activeExternalClock >= 0
                                 ? externalClockEdges[activeExternalClock]
                                 : (!previousClockHigh && outputClockHigh);
      externalTimingClockTriggered =
          (activeRepeatClock >= 0 && externalClockEdges[activeRepeatClock]) ||
          (activeTotalTickClock >= 0 &&
           externalClockEdges[activeTotalTickClock]);
    }
    if (running && !resetPressed && outputClockTriggered &&
        activatePendingLineAtBoundary(WAIT_BOUNDARY_CLOCK, true)) {
      activeExternalClock = activeExternalClockInput(seq);
      activeRepeatClock = activeRepeatExternalClockInput(seq);
      activeTotalTickClock = activeTotalDurationExternalClockInput(seq);
      outputClockHigh = activeExternalClock >= 0
                            ? externalClockHigh[activeExternalClock]
                            : seq.clockHigh;
      outputClockTriggered = activeExternalClock >= 0
                                 ? externalClockEdges[activeExternalClock]
                                 : (!previousClockHigh && outputClockHigh);
      externalTimingClockTriggered =
          (activeRepeatClock >= 0 && externalClockEdges[activeRepeatClock]) ||
          (activeTotalTickClock >= 0 &&
           externalClockEdges[activeTotalTickClock]);
    }
    if (running && !resetPressed && seq.seedGraceRemaining == 0.f &&
        outputClockTriggered && seq.activeStepPlays) {
      if (effectiveGateLength(channel) >= 0.f) {
        clockOutputPulses[channel].reset();
        float fraction = effectiveGateLength(channel) * .01f;
        float interval =
            activeExternalClock >= 0
                ? float(externalClockPhases[activeExternalClock].period)
                : 1.f / std::max(1e-9f, float(seq.activeClockSpec.hz *
                                              getTimeScale()));
        if (fraction > 0.f)
          clockOutputPulses[channel].trigger(
              interval > 0.f ? interval * fraction : 1e-3f);
      } else
        clockOutputPulses[channel].trigger(1e-3f);
    } else if (running && !resetPressed && outputClockTriggered &&
               effectiveGateLength(channel) >= 0.f) {
      clockOutputPulses[channel].reset();
    }
    if (running && !resetPressed &&
        ((outputClockTriggered && seq.activeStepPlays) ||
         externalTimingClockTriggered)) {
      seq.activeClockDisplayPulse = 1.f;
    }
    if (running && !resetPressed && externalTimingClockTriggered) {
      seq.activeExternalTimingDisplayPulse =
          EXTERNAL_TIMING_DISPLAY_PULSE_SECONDS;
    }

    bool externalTotalTickAdvanced = false;
    if (running && activeTotalTickClock >= 0 &&
        externalClockEdges[activeTotalTickClock]) {
      externalTotalTickAdvanced = advanceActiveTotalTickCount(seq);
      activeRepeatClock = activeRepeatExternalClockInput(seq);
    }

    if (running && !externalTotalTickAdvanced && activeRepeatClock >= 0 &&
        externalClockEdges[activeRepeatClock]) {
      advanceActiveProgramBeat(seq,
                               activeTotalDurationExternalClockInput(seq) < 0);
    }

    allowSeedGrace = false;
    if (channelRunHigh && resetSequencePressed) {
      resetActiveSequence(true);
    } else if (channelRunHigh && resetLinePressed) {
      resetActiveProgram(true);
    } else if (channelRunHigh && resetBlockPressed) {
      resetActiveBlock(true);
    }
    if (channelRunHigh && advanceLinePressed) {
      moveToNextLine(false);
    }
    if (channelRunHigh && advanceTokenPressed) {
      advanceActiveProgramStep(seq, true);
    }

    blunchProcessingChannel = previousProcessingChannel;
  }

  struct TimingFrame {
    unsigned clocks = 0, resets = 0, runEdges = 0, clockHigh = 0, runHigh = 0;
    int runChannels = 0;
    std::array<computerscare::blunch::ClockPhase, 4> phases;
  } processingTiming, capturedTiming;
  std::array<TimingFrame, 4096> timingQueue;
  size_t timingRead = 0, timingWrite = 0;
  std::array<std::array<float, 16>, 4> outputRemaining{};
  TimingFrame sampleTiming(float dt) {
    TimingFrame next = capturedTiming;
    next.clocks = next.resets = next.runEdges = next.clockHigh = next.runHigh =
        0;
    for (int i = 0; i < 4; ++i) {
      externalClockTriggers[i].process(
          inputs[EXTERNAL_CLOCK_W_INPUT + i].getVoltage());
      if (externalClockTriggers[i].isHigh()) {
        next.clockHigh |= 1u << i;
        if (!(capturedTiming.clockHigh & (1u << i))) next.clocks |= 1u << i;
      }
      next.phases[i].process(dt, next.clocks & (1u << i));
    }
    if (resetBlockTrigger.process(inputs[RESET_BLOCK_INPUT].getVoltage()))
      next.resets |= 1u;
    if (resetLineTrigger.process(inputs[RESET_LINE_INPUT].getVoltage()))
      next.resets |= 2u;
    if (resetSequenceTrigger.process(inputs[RESET_SEQUENCE_INPUT].getVoltage()))
      next.resets |= 4u;
    next.runChannels = inputs[RUN_INPUT].getChannels();
    for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch) {
      float v = inputs[RUN_INPUT].getVoltage(next.runChannels == 1 ? 0 : ch);
      if (runInputTriggers[ch].process(v)) next.runEdges |= 1u << ch;
      if (v > 1.f) next.runHigh |= 1u << ch;
    }
    return next;
  }
  void process(const ProcessArgs& args) override {
    // Sample external timing even during a UI critical section. Queue changes
    // in order, so two pulses cannot collapse into a single remembered bit.
    auto now = sampleTiming(args.sampleTime);
    bool event = now.clocks || now.resets || now.runEdges ||
                 now.clockHigh != capturedTiming.clockHigh ||
                 now.runHigh != capturedTiming.runHigh ||
                 now.runChannels != capturedTiming.runChannels;
    capturedTiming = now;
    if (event && timingWrite - timingRead < timingQueue.size())
      timingQueue[timingWrite++ % timingQueue.size()] = now;
    std::unique_lock<std::recursive_mutex> guard(stateMutex, std::try_to_lock);
    if (!guard.owns_lock()) {
      deferredSampleTime += args.sampleTime;
      const int ports[] = {CLOCK_OUTPUT, EOC1_OUTPUT, EOC2_OUTPUT, EOC3_OUTPUT};
      for (int p = 0; p < 4; ++p)
        for (int ch = 0; ch < outputs[ports[p]].getChannels(); ++ch) {
          bool high = outputRemaining[p][ch] > 0;
          outputRemaining[p][ch] =
              std::max(0.f, outputRemaining[p][ch] - args.sampleTime);
          outputs[ports[p]].setVoltage(high ? 10.f : 0.f, ch);
        }
      return;
    }
    if (deferredSampleTime > 0)
      for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch)
        for (auto* pulse : {&clockOutputPulses[ch], &tokenMovePulses[ch],
                            &lineCyclePulses[ch], &wrapPulses[ch]})
          pulse->remaining =
              std::max(0.f, pulse->remaining - float(deferredSampleTime));
    processingTiming = timingRead != timingWrite
                           ? timingQueue[timingRead++ % timingQueue.size()]
                           : now;
    ProcessArgs elapsed = args;
    elapsed.sampleTime += deferredSampleTime;
    deferredSampleTime = 0.;
    outputSampleTime = args.sampleTime;
    processFrame(elapsed);
    for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch) {
      outputRemaining[0][ch] = clockOutputPulses[ch].remaining;
      outputRemaining[1][ch] = tokenMovePulses[ch].remaining;
      outputRemaining[2][ch] = lineCyclePulses[ch].remaining;
      outputRemaining[3][ch] = wrapPulses[ch].remaining;
    }
  }

  float effectiveGateLength(int channel) {
    return clamp(
        params[GATE_LENGTH_PARAM].getValue() +
            inputs[GATE_LENGTH_CV_INPUT].getPolyVoltage(channel) * 10.f,
        -10.f, 100.f);
  }
  void processFrame(const ProcessArgs& args) {
    int mode = effectiveGateLength(0) >= 0.f;
    if (mode != lastClockOutputMode) {
      for (auto& pulse : clockOutputPulses) pulse.reset();
      lastClockOutputMode = mode;
    }
    processControlRequests();
    float timeScale = getTimeScale();
    float scaledSampleTime = args.sampleTime * timeScale;
    bool externalClockEdges[4] = {false, false, false, false};
    for (int i = 0; i < 4; i++) {
      externalClockHigh[i] = processingTiming.clockHigh & (1u << i);
      externalClockEdges[i] = processingTiming.clocks & (1u << i);
      externalClockPhases[i] = processingTiming.phases[i];
    }

    bool runHigh = params[RUN_PARAM].getValue() > 0.5f;
    bool startAllNow = startAllRequested;
    startAllRequested = false;
    if (startAllNow) {
      params[RUN_PARAM].setValue(1.f);
      runHigh = true;
      int previousProcessingChannel = blunchProcessingChannel;
      for (int channel = 0; channel < MAX_POLY_CHANNELS; channel++) {
        blunchProcessingChannel = channel;
        BlunchSequencerRuntime& channelSequencer = sequencers[channel];
        bool changed = channelHasPendingFormula(channel);
        bool valid = applyChangesBeforeStart();
        rememberedRunning[channel] =
            valid && !channelSequencer.activeProgram.empty();
        channelSequencer.running = rememberedRunning[channel];
        if (channelSequencer.running && !changed) {
          channelSequencer.repeatSequenceVisits.clear();
          resetSeededRandomSerials(channelSequencer);
          applyActiveProgramStep(channelSequencer);
        }
      }
      blunchProcessingChannel = previousProcessingChannel;
      refreshChannelsEditorState(true);
      editorViewDirty = true;
    }
    if (runHigh && !lastRunHigh && !startAllNow) {
      restartRememberedSequencers();
    }
    if (!runHigh && lastRunHigh) {
      stopAllSequencersRememberingRunning();
    }
    lastRunHigh = runHigh;
    updateRunInputState(runHigh);
    int runInputChannels = runInputChannelCount();
    unsigned manualReset = manualResets.exchange(0, std::memory_order_relaxed);
    unsigned resets = processingTiming.resets | manualReset;
    bool resetBlockPressed = resets & 1u;
    bool resetLinePressed = resets & 2u;
    bool resetSequencePressed = resets & 4u;
    bool resetPressed =
        resetBlockPressed || resetLinePressed || resetSequencePressed;
    if (resetPressed) {
      resetClockIgnoreTimer.reset();
      resetClockIgnoreActive = true;
    }
    float resetClockIgnoreElapsed =
        resetClockIgnoreActive ? resetClockIgnoreTimer.process(args.sampleTime)
                               : 1e-3f;
    bool ignoreClockInputs =
        resetClockIgnoreActive && resetClockIgnoreElapsed <= 1e-3f;
    if (resetClockIgnoreElapsed > 1e-3f) {
      resetClockIgnoreActive = false;
    }
    if (ignoreClockInputs) {
      for (int i = 0; i < 4; i++) {
        externalClockEdges[i] = false;
      }
    }
    int lineAdvanceClock = advanceModeExternalClock(AUTO_ADVANCE_PARAM);
    int blockAdvanceClock = advanceModeExternalClock(AUTO_BLOCK_ADVANCE_PARAM);
    bool advanceLinePressed = lineAdvanceClock >= 0 && !ignoreClockInputs &&
                              externalClockEdges[lineAdvanceClock];
    bool advanceTokenPressed = blockAdvanceClock >= 0 && !ignoreClockInputs &&
                               externalClockEdges[blockAdvanceClock];

    polyChannels = selectedOutputChannelCount();
    outputs[PHASE_OUTPUT].setChannels(polyChannels);
    outputs[CLOCK_OUTPUT].setChannels(polyChannels);
    outputs[EOC1_OUTPUT].setChannels(polyChannels);
    outputs[EOC2_OUTPUT].setChannels(polyChannels);
    outputs[EOC3_OUTPUT].setChannels(polyChannels);
    // Collect this frame's semantic events, not the one-ms output pulse.
    // Evaluate the leader first so channel numbering cannot add a sample delay.
    std::fill(boundaryEvents, boundaryEvents + MAX_POLY_CHANNELS, 0u);
    auto processChannel = [&](int channel) {
      bool channelRunHigh =
          runHigh && runInputAllowsChannel(runInputChannels, channel);
      processSequencerChannel(channel, scaledSampleTime, externalClockEdges,
                              channelRunHigh, resetBlockPressed,
                              resetLinePressed, resetSequencePressed,
                              advanceLinePressed, advanceTokenPressed);
    };
    bool leaderActive = syncSource >= 0 && syncSource < polyChannels;
    if (leaderActive) processChannel(syncSource);
    bool syncNow = leaderActive && !resetPressed && runHigh &&
                   runInputAllowsChannel(runInputChannels, syncSource) &&
                   sequencers[syncSource].running &&
                   (boundaryEvents[syncSource] & (1u << syncEvent));
    for (int channel = 0; channel < polyChannels; channel++) {
      if (leaderActive && channel == syncSource) continue;
      if (syncNow && sequencers[channel].running &&
          runInputAllowsChannel(runInputChannels, channel) &&
          !sequencers[channel].activeProgram.empty()) {
        int previous = blunchProcessingChannel;
        blunchProcessingChannel = channel;
        // Restarts use Now, preserving Draft and the normal Next/Wait rules.
        // A patched Seed CV retains its grace window on this shared boundary.
        allowSeedGrace = true;
        clockOutputPulses[channel].reset();
        if (syncRestart == 0)
          resetActiveBlock(true);
        else if (syncRestart == 1)
          resetActiveProgram(true);
        else
          resetActiveSequence(true);
        allowSeedGrace = false;
        blunchProcessingChannel = previous;
      }
      processChannel(channel);
    }
    for (int channel = polyChannels; channel < MAX_POLY_CHANNELS; channel++) {
      clockOutputPulses[channel].reset();
      sequencers[channel].activeClockOutputHigh = false;
    }
    for (int channel = 0; channel < polyChannels; channel++) {
      bool clockPulseHigh =
          clockOutputPulses[channel].process(outputSampleTime);
      sequencers[channel].activeClockOutputHigh = clockPulseHigh;
      sequencers[channel].activeClockDisplayPulse *=
          std::max(0.f, 1.f - args.sampleTime * 5.f);
      if (sequencers[channel].activeClockDisplayPulse < 0.001f) {
        sequencers[channel].activeClockDisplayPulse = 0.f;
      }
      sequencers[channel].activeExternalTimingDisplayPulse -= args.sampleTime;
      if (sequencers[channel].activeExternalTimingDisplayPulse <= 0.f) {
        sequencers[channel].activeExternalTimingDisplayPulse = 0.f;
      }
      int sourceClock = activeExternalClockInput(sequencers[channel]);
      float phase = sourceClock >= 0 ? externalClockPhases[sourceClock].phase()
                                     : sequencers[channel].clockPhase;
      outputs[PHASE_OUTPUT].setVoltage(clamp(phase, 0.f, 1.f) * 10.f, channel);
      outputs[CLOCK_OUTPUT].setVoltage(clockPulseHigh ? 10.f : 0.f, channel);
      outputs[EOC1_OUTPUT].setVoltage(
          tokenMovePulses[channel].process(outputSampleTime) ? 10.f : 0.f,
          channel);
      outputs[EOC2_OUTPUT].setVoltage(
          lineCyclePulses[channel].process(outputSampleTime) ? 10.f : 0.f,
          channel);
      outputs[EOC3_OUTPUT].setVoltage(
          wrapPulses[channel].process(outputSampleTime) ? 10.f : 0.f, channel);
    }
    for (int channel = polyChannels; channel < MAX_POLY_CHANNELS; channel++) {
      clockOutputPulses[channel].process(outputSampleTime);
      sequencers[channel].activeClockDisplayPulse = 0.f;
      sequencers[channel].activeExternalTimingDisplayPulse = 0.f;
      tokenMovePulses[channel].process(outputSampleTime);
      lineCyclePulses[channel].process(outputSampleTime);
      wrapPulses[channel].process(outputSampleTime);
    }
    lights[SYNTAX_ERROR_LIGHT].setBrightness(syntaxError ? 1.f : 0.f);
  }

  void fromJson(json_t* root) override {
    StateGuard guard(stateMutex);
    if (json_object_get(json_object_get(root, "data"), "fontHeightOrigin")) {
      Module::fromJson(root);
      return;
    }
    // Rebase legacy saved heights before Rack clamps them to the new range.
    std::unique_ptr<json_t, void (*)(json_t*)> adjusted(json_deep_copy(root),
                                                        json_decref);
    if (!adjusted) {
      Module::fromJson(root);
      return;
    }
    json_t* saved = json_object_get(adjusted.get(), "params");
    if (!json_is_array(saved)) {
      saved = json_array();
      json_object_set_new(adjusted.get(), "params", saved);
    }
    size_t index;
    json_t* param;
    bool found = false;
    json_array_foreach(saved, index, param) {
      if (json_integer_value(json_object_get(param, "id")) !=
          EDITOR_FONT_HEIGHT_PARAM)
        continue;
      float old = float(json_number_value(json_object_get(param, "value")));
      json_object_set_new(param, "value",
                          json_real(old - BLUNCH_FONT_HEIGHT_BASE));
      found = true;
    }
    if (!found) {
      auto* param = json_object();
      json_object_set_new(param, "id", json_integer(EDITOR_FONT_HEIGHT_PARAM));
      json_object_set_new(param, "value", json_real(-BLUNCH_FONT_HEIGHT_BASE));
      json_array_append_new(saved, param);
    }
    Module::fromJson(adjusted.get());
  }
  json_t* dataToJson() override {
    StateGuard guard(stateMutex);
    json_t* rootJ = json_object();
    json_object_set_new(rootJ, "compactUi", json_boolean(compactUi));
    json_object_set_new(rootJ, "fontHeightOrigin",
                        json_real(BLUNCH_FONT_HEIGHT_BASE));
    json_t* channelTextsJ = json_array();
    for (int channel = 0; channel < MAX_POLY_CHANNELS; channel++) {
      const std::string& text = sequenceEditorStates[channel].text;
      json_array_append_new(channelTextsJ,
                            json_stringn(text.c_str(), text.size()));
    }
    json_object_set_new(rootJ, "channelTexts", channelTextsJ);
    json_t* startedJ = json_array();
    for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch)
      json_array_append_new(startedJ,
                            json_boolean(lastRunHigh ? sequencers[ch].running
                                                     : rememberedRunning[ch]));
    json_object_set_new(rootJ, "channelStarted", startedJ);
    json_t* nowJ = json_array();
    json_t* nextJ = json_array();
    json_t* unitsJ = json_array();
    for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch) {
      json_array_append_new(nowJ, json_string(layerPage(ch, NOW).c_str()));
      json_t* channelUnits = json_array();
      for (int line = 0; line < layerLineCount(ch); ++line) {
        auto found = runningLineUnits[ch].find(line);
        auto unit = found == runningLineUnits[ch].end() ? defaultNumberUnit
                                                        : found->second;
        json_array_append_new(
            channelUnits,
            json_string(blunch::language::clockUnitName(unit).c_str()));
      }
      json_array_append_new(unitsJ, channelUnits);
      json_t* queued = json_object();
      json_t* lines = json_array();
      for (const auto& line : pendingFormulas[ch].lines) {
        json_t* entry = json_object();
        json_object_set_new(entry, "line", json_integer(line.first));
        json_object_set_new(
            entry, "unit",
            json_string(
                blunch::language::clockUnitName(line.second.unit).c_str()));
        json_object_set_new(entry, "text",
                            json_string(line.second.text.c_str()));
        json_array_append_new(lines, entry);
      }
      json_object_set_new(queued, "lines", lines);
      json_object_set_new(queued, "jump",
                          json_integer(pendingFormulas[ch].line));
      json_object_set_new(queued, "page",
                          json_boolean(pendingFormulas[ch].page));
      json_array_append_new(nextJ, queued);
    }
    json_object_set_new(rootJ, "nowTexts", nowJ);
    json_object_set_new(rootJ, "nowUnits", unitsJ);
    json_object_set_new(rootJ, "nextFormulas", nextJ);
    json_object_set_new(rootJ, "formulaLayer", json_integer(formulaLayer));
    json_object_set_new(rootJ, "syncSource", json_integer(syncSource));
    json_object_set_new(rootJ, "syncEvent", json_integer(syncEvent));
    json_object_set_new(rootJ, "syncRestart", json_integer(syncRestart));
    json_object_set_new(rootJ, "text",
                        json_stringn(sequenceEditorStates[0].text.c_str(),
                                     sequenceEditorStates[0].text.size()));
    json_t* activeLinesJ = json_array();
    for (int channel = 0; channel < MAX_POLY_CHANNELS; channel++) {
      json_array_append_new(activeLinesJ,
                            json_integer(sequencers[channel].activeLine));
    }
    json_object_set_new(rootJ, "activeLines", activeLinesJ);
    json_object_set_new(rootJ, "focusedLine", json_integer(selectedLine));
    json_object_set_new(rootJ, "focusedChannel", json_integer(focusedChannel));
    json_object_set_new(rootJ, "playbackChannel",
                        json_integer(playbackChannel));
    json_object_set_new(rootJ, "activeLine",
                        json_integer(activeSequencer().activeLine));
    json_object_set_new(rootJ, "width", json_real(width));
    json_object_set_new(
        rootJ, "editorViewMode",
        json_string(showingChannelsView() ? "channels" : "sequence"));
    json_object_set_new(rootJ, "editorFitLines", json_boolean(editorFitLines));
    json_object_set_new(
        rootJ, "editorTheme",
        json_string(computerscare::text_editor::editorTheme(editorTheme).name));
    json_object_set_new(rootJ, "editorLineWrapping",
                        json_boolean(editorLineWrapping));
    json_object_set_new(rootJ, "runInputMode", json_integer(runInputMode));
    json_object_set_new(
        rootJ, "defaultNumberUnit",
        json_string(
            blunch::language::clockUnitName(defaultNumberUnit).c_str()));
    json_object_set_new(rootJ, "playbackDisplayStyle",
                        json_integer(playbackDisplayStyle));
    json_object_set_new(rootJ, "playbackBars", json_boolean(playbackBars));
    return rootJ;
  }

  void dataFromJson(json_t* rootJ) override {
    compactUi = json_is_true(json_object_get(rootJ, "compactUi"));
    StateGuard guard(stateMutex);
    for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch) {
      runningLineTexts[ch].clear();
      runningLineUnits[ch].clear();
      sequencers[ch].repeatSequenceVisits.clear();
      pendingFormulas[ch] = PendingFormula{};
    }
    auto* themeJ = json_object_get(rootJ, "editorTheme");
    editorTheme = json_is_string(themeJ)
                      ? computerscare::text_editor::editorThemeId(
                            json_string_value(themeJ))
                      : 0;
    json_t* fitLinesJ = json_object_get(rootJ, "editorFitLines");
    editorFitLines = !json_is_boolean(fitLinesJ) || json_is_true(fitLinesJ);
    json_t* unitJ = json_object_get(rootJ, "defaultNumberUnit");
    if (json_is_string(unitJ)) {
      auto unit = blunch::language::parseClockUnit(json_string_value(unitJ));
      if (unit != blunch::language::ClockUnit::Unknown)
        defaultNumberUnit = unit;
    }
    json_t* styleJ = json_object_get(rootJ, "playbackDisplayStyle");
    if (json_is_integer(styleJ))
      playbackDisplayStyle =
          std::max(0, std::min(4, (int)json_integer_value(styleJ)));
    json_t* barsJ = json_object_get(rootJ, "playbackBars");
    // Preserve the appearance of older patches that coupled bars to Full.
    playbackBars = json_is_boolean(barsJ)
                       ? json_is_true(barsJ)
                       : !json_is_integer(styleJ) || playbackDisplayStyle == 0;
    json_t* channelTextsJ = json_object_get(rootJ, "channelTexts");
    if (channelTextsJ) {
      size_t index;
      json_t* textJ;
      json_array_foreach(channelTextsJ, index, textJ) {
        if (index >= MAX_POLY_CHANNELS) {
          break;
        }
        if (json_is_string(textJ)) {
          sequenceEditorStates[index].text = json_string_value(textJ);
          sequenceEditorStates[index].dirty = true;
        }
      }
    }
    json_t* textJ = json_object_get(rootJ, "text");
    if (textJ && !channelTextsJ) {
      sequenceEditorStates[0].text = json_string_value(textJ);
      sequenceEditorStates[0].dirty = true;
    }
    json_t* focusedLineJ = json_object_get(rootJ, "focusedLine");
    if (focusedLineJ) {
      selectedLine = json_integer_value(focusedLineJ);
      selectedLineDirty = true;
    }
    json_t* focusedChannelJ = json_object_get(rootJ, "focusedChannel");
    if (focusedChannelJ) {
      focusedChannel =
          std::max(0, std::min((int)json_integer_value(focusedChannelJ),
                               MAX_POLY_CHANNELS - 1));
      channelsCursorChannel = focusedChannel;
    }
    json_t* playbackChannelJ = json_object_get(rootJ, "playbackChannel");
    if (playbackChannelJ) {
      playbackChannel =
          std::max(0, std::min((int)json_integer_value(playbackChannelJ),
                               MAX_POLY_CHANNELS - 1));
    }
    json_t* activeLinesJ = json_object_get(rootJ, "activeLines");
    if (activeLinesJ) {
      size_t index;
      json_t* activeLineJ;
      json_array_foreach(activeLinesJ, index, activeLineJ) {
        if (index >= MAX_POLY_CHANNELS) {
          break;
        }
        if (json_is_integer(activeLineJ)) {
          sequencers[index].activeLine = json_integer_value(activeLineJ);
        }
      }
    }
    json_t* activeLineJ = json_object_get(rootJ, "activeLine");
    if (activeLineJ && !activeLinesJ) {
      activeSequencer().activeLine = json_integer_value(activeLineJ);
    }
    json_t* nowTextsJ = json_object_get(rootJ, "nowTexts");
    json_t* nowUnitsJ = json_object_get(rootJ, "nowUnits");
    int previousFocusedChannel = focusedChannel;
    for (int channel = 0; channel < MAX_POLY_CHANNELS; channel++) {
      json_t* nowTextJ = json_array_get(nowTextsJ, channel);
      bool hasNow = json_is_string(nowTextJ);
      std::string nowText = hasNow ? json_string_value(nowTextJ)
                                   : sequenceEditorStates[channel].text;
      if (hasNow)
        for (int line = 0; line < getLineCount(nowText); ++line)
          runningLineTexts[channel][line] = getLineInfo(nowText, line).text;
      for (int line = 0; line < getLineCount(nowText); ++line) {
        json_t* unitJ =
            json_array_get(json_array_get(nowUnitsJ, channel), line);
        if (json_is_string(unitJ))
          runningLineUnits[channel][line] =
              blunch::language::parseClockUnit(json_string_value(unitJ));
      }
      prepareRunningPage(channel);
      // A restored empty/invalid page must not inherit constructor examples.
      sequencers[channel].activeProgram.clear();
      if (nowText.empty()) {
        sequencers[channel].activeLineText.clear();
        stopSequencer(channel, true);
        continue;
      }
      focusedChannel = channel;
      int line = std::max(0, std::min(sequencers[channel].activeLine,
                                      getLineCount(nowText) - 1));
      sequencers[channel].activeLine = line;
      if (!commitLine(line, true, !hasNow)) stopSequencer(channel, true);
    }
    focusedChannel = previousFocusedChannel;
    // Restore channel intent independently of master Run and live Run CV.
    // Older patches did not save it and retain their previous startup behavior.
    json_t* startedJ = json_object_get(rootJ, "channelStarted");
    lastRunHigh = params[RUN_PARAM].getValue() > .5f;
    for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch) {
      json_t* state = json_array_get(startedJ, ch);
      bool started = channelHasFormula(ch) &&
                     (!json_is_boolean(state) || json_is_true(state));
      rememberedRunning[ch] = started;
      if (started && lastRunHigh)
        sequencers[ch].running = true;
      else
        stopSequencer(ch);
    }
    json_t* nextFormulasJ = json_object_get(rootJ, "nextFormulas");
    for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch) {
      json_t* queued = json_array_get(nextFormulasJ, ch);
      if (!json_is_object(queued)) continue;
      auto& next = pendingFormulas[ch];
      next.line =
          std::max(-1, std::min(4095, int(json_integer_value(
                                          json_object_get(queued, "jump")))));
      next.page = json_is_true(json_object_get(queued, "page"));
      json_t* lines = json_object_get(queued, "lines");
      size_t index;
      json_t* entry;
      json_array_foreach(lines, index, entry) {
        if (index >= 4096) break;
        json_t* lineJ = json_object_get(entry, "line");
        json_t* textJ = json_object_get(entry, "text");
        if (!json_is_integer(lineJ) || !json_is_string(textJ)) continue;
        int line = json_integer_value(lineJ);
        if (line < 0 || line > 4095) continue;
        StagedLine staged;
        staged.text = json_string_value(textJ);
        json_t* unitJ = json_object_get(entry, "unit");
        staged.unit =
            json_is_string(unitJ)
                ? blunch::language::parseClockUnit(json_string_value(unitJ))
                : defaultNumberUnit;
        auto info = getLineInfo(layerPage(ch, NOW), line);
        if (isBlankLine(staged.text) ||
            parseLineProgram(line, info.begin, staged.text, staged.program,
                             staged.unit))
          next.lines[line] = std::move(staged);
      }
    }
    auto syncSetting = [&](const char* key, int fallback, int low, int high) {
      json_t* value = json_object_get(rootJ, key);
      return json_is_integer(value)
                 ? std::max(low, std::min(high, int(json_integer_value(value))))
                 : fallback;
    };
    syncSource = syncSetting("syncSource", -1, -1, 15);
    syncEvent = syncSetting("syncEvent", 1, 0, 2);
    syncRestart = syncSetting("syncRestart", 1, 0, 2);
    json_t* layerJ = json_object_get(rootJ, "formulaLayer");
    formulaLayer = json_is_integer(layerJ)
                       ? FormulaLayer(std::max(
                             0, std::min(2, int(json_integer_value(layerJ)))))
                       : DRAFT;
    peekNow = false;
    json_t* editorViewModeJ = json_object_get(rootJ, "editorViewMode");
    if (editorViewModeJ) {
      std::string mode = json_string_value(editorViewModeJ);
      editorViewMode = mode == "channels" ? BlunchEditorViewMode::Channels
                                          : BlunchEditorViewMode::Sequence;
      editorViewDirty = true;
    }
    json_t* widthJ = json_object_get(rootJ, "width");
    if (widthJ) {
      width = std::max(MIN_WIDTH, (float)json_number_value(widthJ));
    }
    json_t* editorLineWrappingJ = json_object_get(rootJ, "editorLineWrapping");
    if (editorLineWrappingJ) {
      editorLineWrapping = json_boolean_value(editorLineWrappingJ);
    }
    json_t* runInputModeJ = json_object_get(rootJ, "runInputMode");
    if (runInputModeJ) {
      runInputMode =
          std::max(0, std::min((int)json_integer_value(runInputModeJ),
                               BLUNCH_RUN_INPUT_MODE_COUNT - 1));
    }
  }

  void onRandomize() override {
    StateGuard guard(stateMutex);
    if (showingChannelsView()) {
      randomizeActiveChannelsLine();
    } else {
      randomizeSelectedLine();
    }
  }

  bool parseLineProgram(
      int line, int lineBegin, const std::string& lineText,
      std::vector<BlunchProgramStep>& program,
      blunch::language::ClockUnit unit = blunch::language::ClockUnit::Unknown) {
    (void)line;
    ++compiledLineCount;
    return blunch::program::compileLineProgram(
        lineText, lineBegin, externalClockInputIndex, program,
        unit == blunch::language::ClockUnit::Unknown ? defaultNumberUnit
                                                     : unit);
  }

  void captureBaseStepState(BlunchProgramStep& step) {
    blunch::program::captureBaseStepState(step);
  }

  void restoreBaseStepState(BlunchProgramStep& step) {
    blunch::program::restoreBaseStepState(step);
  }

  void resetSeededRandomSerials(BlunchSequencerRuntime& seq) {
    seq.latchedSeed = requestedSeedValue();
    seq.seedLatched = true;
    for (size_t i = 0; i < seq.activeProgram.size(); i++) {
      seq.activeProgram[i].seededClockSerial = 0;
      seq.activeProgram[i].seededProbabilitySerial = 0;
      seq.activeProgram[i].seededRepeatSerial = 0;
      seq.activeProgram[i].seededTotalDurationSerial = 0;
    }
  }

  bool isBranchLocalTotalDuration(const BlunchProgramStep& step) const {
    return blunch::program::isBranchLocalTotalDuration(step);
  }

  int seededRandomEventIndex(BlunchSequencerRuntime& seq,
                             BlunchProgramStep& step, int role) {
    if (!seededRandomEnabled()) {
      return 0;
    }

    if (role == SEEDED_RANDOM_CLOCK || role == SEEDED_RANDOM_PROBABILITY) {
      if (step.hasTotalDurationGroup && step.totalDurationIsTickCount &&
          !isBranchLocalTotalDuration(step)) {
        return seq.activeTotalDurationTicks;
      }
      if (!step.hasDuration && step.repeat > 1) {
        return seq.activeProgramBeat;
      }
    }

    switch (role) {
      case SEEDED_RANDOM_CLOCK:
        return step.seededClockSerial++;
      case SEEDED_RANDOM_PROBABILITY:
        return step.seededProbabilitySerial++;
      case SEEDED_RANDOM_REPEAT:
        return step.seededRepeatSerial++;
      case SEEDED_RANDOM_TOTAL_DURATION:
        return step.seededTotalDurationSerial++;
      default:
        return 0;
    }
  }

  float randomFloatForEvent(const BlunchSequencerRuntime& seq, int role,
                            int eventIndex, int drawIndex) {
    if (!seededRandomEnabled()) {
      return random::uniform();
    }
    return blunch::sequencer::seededRandomFloat(
        seedValue(), activeContextChannel(), seq.activeLine,
        seq.activeProgramIndex, role, eventIndex, drawIndex);
  }

  bool commitLine(int line, bool resetPhase, bool acceptEdits = true) {
    StateGuard guard(stateMutex);
    BlunchLineInfo lineInfo = getLineInfo(sequenceEditorState().text, line);
    auto& running = runningLineTexts[activeContextChannel()];
    if (running.empty()) {
      for (int i = 0; i < getLineCount(sequenceEditorState().text); ++i) {
        running[i] = getLineInfo(sequenceEditorState().text, i).text;
        runningLineUnits[activeContextChannel()][i] = defaultNumberUnit;
        prepareRunningLine(activeContextChannel(), i, running[i],
                           defaultNumberUnit);
      }
    }
    auto existing = running.find(line);
    if (!acceptEdits && existing != running.end())
      lineInfo = getLineInfo(layerPage(activeContextChannel(), NOW), line);
    if (isBlankLine(lineInfo.text)) {
      running[line] = "";
      activeSequencer().activeLine = line;
      activeSequencer().activeLineText.clear();
      activeSequencer().repeatSequenceVisits.erase(line);
      activeSequencer().activeProgram.clear();
      stopSequencer(activeContextChannel(), true);
      return true;
    }
    auto& units = runningLineUnits[activeContextChannel()];
    auto savedUnit = units.find(line);
    auto unit = !acceptEdits && savedUnit != units.end() ? savedUnit->second
                                                         : defaultNumberUnit;
    auto& cached = compiledRunning[activeContextChannel()][line];
    if (acceptEdits && (cached.text != lineInfo.text || cached.unit != unit ||
                        cached.program.empty()))
      prepareRunningLine(activeContextChannel(), line, lineInfo.text, unit);
    if (cached.text != lineInfo.text || cached.unit != unit ||
        cached.program.empty()) {
      setSyntaxError(line, line == activeSequencer().activeLine
                               ? activeSequencer().activeLineText
                               : checkedFocusedLineText);
      return false;
    }

    clearSyntaxError();
    running[line] = lineInfo.text;
    units[line] = unit;
    if (acceptEdits) activeSequencer().repeatSequenceVisits.erase(line);
    activeSequencer().loadActiveProgram(line, lineInfo.text, cached.program,
                                        resetPhase);
    // Cached AST ranges are local to their line. Layout changes must not
    // require recompiling the submitted program on the audio thread.
    for (auto& step : activeSequencer().activeProgram) {
      int delta = lineInfo.begin - step.sourceLineBegin;
      step.sourceLineBegin = lineInfo.begin;
      for (int* range :
           {&step.highlightBegin, &step.highlightEnd,
            &step.repeatHighlightBegin, &step.repeatHighlightEnd,
            &step.baseRepeatHighlightBegin, &step.baseRepeatHighlightEnd,
            &step.totalDurationHighlightBegin, &step.totalDurationHighlightEnd,
            &step.baseTotalDurationHighlightBegin,
            &step.baseTotalDurationHighlightEnd})
        *range += delta;
    }
    resetSeededRandomSerials(activeSequencer());
    auto staged = pendingEdit().lines.find(line);
    if (acceptEdits && staged != pendingEdit().lines.end() &&
        staged->second.text == lineInfo.text)
      pendingEdit().lines.erase(staged);
    applyActiveProgramStep(activeSequencer());
    return true;
  }

  void clearPendingLine() { pendingEdit() = PendingFormula{}; }

  void replaceLineText(int line, const std::string& replacement) {
    BlunchLineInfo lineInfo = getLineInfo(sequenceEditorState().text, line);
    sequenceEditorState().text.replace(
        lineInfo.begin, lineInfo.end - lineInfo.begin, replacement);
    sequenceEditorState().dirty = true;
  }

  void replaceLineTextForChannel(int channel, int line,
                                 const std::string& replacement) {
    channel = clampChannel(channel);
    BlunchLineInfo lineInfo =
        getLineInfo(sequenceEditorStates[channel].text, line);
    sequenceEditorStates[channel].text.replace(
        lineInfo.begin, lineInfo.end - lineInfo.begin, replacement);
    sequenceEditorStates[channel].dirty = true;
  }

  void discardChannelPending(int channel, bool both = false) {
    StateGuard guard(stateMutex);
    channel = clampChannel(channel);
    bool discardDraft = channelHasDraft(channel);
    FormulaLayer restore = discardDraft && !both ? NEXT : NOW;
    std::string restored = layerPage(channel, restore);
    if (!discardDraft || both) pendingFormulas[channel] = PendingFormula{};
    auto& state = sequenceEditorStates[channel];
    state.text = restored;
    state.cursor = std::min(state.cursor, int(restored.size()));
    state.selection = state.cursor;
    state.dirty = true;
    if (channel == focusedChannel) {
      clearSyntaxError();
      checkedFocusedLineText = getLineInfo(restored, selectedLine).text;
    }
    refreshChannelsEditorState(true);
    editorViewDirty = true;
  }

  void syncChannelsEditorEdit(int channel) {
    if (!channelsEditorEditingEnabled(channel)) {
      return;
    }
    if (channelsEditorState.text.empty()) {
      return;
    }
    channel = clampChannel(channel);
    if (channel >= getLineCount(channelsEditorState.text)) {
      return;
    }

    BlunchLineInfo rowInfo = getLineInfo(channelsEditorState.text, channel);
    int activeLine = channelOverviewLine(channel);
    if (rowInfo.text ==
        getLineInfo(sequenceEditorStates[channel].text, activeLine).text)
      return;
    replaceLineTextForChannel(channel, activeLine, rowInfo.text);
    auto& source = sequenceEditorStates[channel];
    BlunchLineInfo updated = getLineInfo(source.text, activeLine);
    int column = std::max(0, channelsEditorState.cursor - rowInfo.begin);
    source.cursor = updated.begin + std::min(column, int(rowInfo.text.size()));
    source.selection = source.cursor;
    if (params[LIVE_APPLY_PARAM].getValue() > .5f) {
      int previous = focusedChannel;
      focusedChannel = channel;
      executePage();
      focusedChannel = previous;
    }
  }

  void bakeTime() {
    StateGuard guard(stateMutex);
    const double factor = std::pow(2., params[SPEED_OF_TIME_PARAM].getValue());
    if (factor == 1.) return;
    using namespace blunch::time_bake;
    std::array<Result, MAX_POLY_CHANNELS> drafts, active;
    std::array<std::map<int, std::string>, MAX_POLY_CHANNELS> now;
    std::array<PendingFormula, MAX_POLY_CHANNELS> next;
    std::array<BlunchSequencerRuntime, MAX_POLY_CHANNELS> runtime;
    for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch) {
      drafts[ch] =
          page(sequenceEditorStates[ch].text, defaultNumberUnit, factor);
      now[ch] = runningLineTexts[ch];
      next[ch] = pendingFormulas[ch];
      runtime[ch] = sequencers[ch];
      auto unitFor = [&](int line) {
        auto found = runningLineUnits[ch].find(line);
        return found == runningLineUnits[ch].end() ||
                       found->second == blunch::language::ClockUnit::Unknown
                   ? defaultNumberUnit
                   : found->second;
      };
      for (auto& entry : now[ch])
        entry.second = line(entry.second, unitFor(entry.first), factor).text;
      for (auto& entry : next[ch].lines) {
        auto& staged = entry.second;
        if (staged.unit == blunch::language::ClockUnit::Unknown)
          staged.unit = defaultNumberUnit;
        staged.text = line(staged.text, staged.unit, factor).text;
        if (!parseLineProgram(entry.first, 0, staged.text, staged.program,
                              staged.unit))
          throw std::runtime_error("Cannot remap staged formula");
      }
      auto& seq = runtime[ch];
      for (auto& visit : seq.repeatSequenceVisits)
        visit.second.text =
            line(visit.second.text, unitFor(visit.first), factor).text;
      if (seq.activeProgram.empty()) continue;
      active[ch] = line(seq.activeLineText, unitFor(seq.activeLine), factor);
      std::string nowPage;
      for (int row = 0; row <= seq.activeLine; ++row) {
        if (row) nowPage += '\n';
        auto found = now[ch].find(row);
        if (found != now[ch].end()) nowPage += found->second;
      }
      int newBegin = getLineInfo(nowPage, seq.activeLine).begin;
      std::vector<BlunchProgramStep> program;
      if (!parseLineProgram(seq.activeLine, newBegin, active[ch].text, program,
                            unitFor(seq.activeLine)) ||
          program.size() != seq.activeProgram.size())
        throw std::runtime_error("Time remap changed the formula structure");
      for (size_t i = 0; i < program.size(); ++i) {
        auto& step = program[i];
        const auto& old = seq.activeProgram[i];
        auto location = [&](int value) {
          return newBegin +
                 active[ch].position(std::max(0, value - old.sourceLineBegin));
        };
        step.spec = old.spec;
        if (old.externalClockInput < 0) scale(step.spec, factor);
        step.isRest = old.isRest;
        step.skipOnMiss = old.skipOnMiss;
        step.probability = old.probability;
        step.repeat = old.repeat;
        step.hasDuration = old.hasDuration;
        step.durationSeconds = old.durationSeconds / factor;
        step.repeatExternalClockInput = old.repeatExternalClockInput;
        step.repeatHighlightBegin = location(old.repeatHighlightBegin);
        step.repeatHighlightEnd = location(old.repeatHighlightEnd);
        step.repeatHighlightIsOwn = old.repeatHighlightIsOwn;
        step.highlightBegin = location(old.highlightBegin);
        step.highlightEnd = location(old.highlightEnd);
        step.hasTotalDurationGroup = old.hasTotalDurationGroup;
        step.totalDurationBranchLocal = old.totalDurationBranchLocal;
        step.totalDurationGroupId = old.totalDurationGroupId;
        step.totalDurationGroupStart = old.totalDurationGroupStart;
        step.totalDurationGroupEnd = old.totalDurationGroupEnd;
        step.totalDurationIsTickCount = old.totalDurationIsTickCount;
        step.totalDurationTicks = old.totalDurationTicks;
        step.totalDurationIsRandom = old.totalDurationIsRandom;
        step.totalDurationExternalClockInput =
            old.totalDurationExternalClockInput;
        step.totalDurationSeconds = old.totalDurationSeconds / factor;
        step.totalDurationHighlightBegin =
            location(old.totalDurationHighlightBegin);
        step.totalDurationHighlightEnd =
            location(old.totalDurationHighlightEnd);
        step.seededClockSerial = old.seededClockSerial;
        step.seededProbabilitySerial = old.seededProbabilitySerial;
        step.seededRepeatSerial = old.seededRepeatSerial;
        step.seededTotalDurationSerial = old.seededTotalDurationSerial;
      }
      seq.activeLineText = active[ch].text;
      seq.activeProgram = std::move(program);
      if (blunch::sequencer::activeExternalClockInput(seq) < 0)
        scale(seq.activeClockSpec, factor);
      seq.activeProgramElapsedSeconds /= factor;
      seq.activeTotalDurationElapsedSeconds /= factor;
      seq.nestedChoiceSeconds /= factor;
      seq.seedGraceClockCatchup /= factor;
      seq.seedGraceProgramCarry /= factor;
      seq.seedGraceTotalCarry /= factor;
      blunch::sequencer::syncActiveHighlightFromStep(seq);
    }
    // Commit only after every Draft/Next/Now page validates.
    for (int ch = 0; ch < MAX_POLY_CHANNELS; ++ch) {
      auto& state = sequenceEditorStates[ch];
      state.cursor = drafts[ch].position(state.cursor);
      state.selection = drafts[ch].position(state.selection);
      state.text = std::move(drafts[ch].text);
      state.dirty = true;
      runningLineTexts[ch] = std::move(now[ch]);
      prepareRunningPage(ch);
      pendingFormulas[ch] = std::move(next[ch]);
      sequencers[ch] = std::move(runtime[ch]);
    }
    params[SPEED_OF_TIME_PARAM].setValue(0.f);
    getParamQuantity(SPEED_OF_TIME_PARAM)->setImmediateValue(0.f);
    checkedFocusedLineText.clear();
    refreshChannelsEditorState(true);
    editorViewDirty = true;
  }

  std::string randomTemplateError;
  std::string generateRandomProgram(bool startup) {
    try {
      json_error_t error;
      std::string path =
          asset::plugin(pluginInstance, "res/programs/blunch-random.json");
      std::unique_ptr<json_t, void (*)(json_t*)> root(
          json_load_file(path.c_str(), JSON_REJECT_DUPLICATES, &error),
          json_decref);
      if (!root) throw std::runtime_error(std::string(error.text));
      auto catalogue = blunch::random_program::readCatalogue(root.get());
      unsigned int entropy =
          (unsigned int)std::floor(double(random::uniform()) * 4294967296.);
      std::string result = blunch::random_program::expandTemplate(
          catalogue, startup ? catalogue.startup : catalogue.randomize,
          entropy);
      std::istringstream lines(result);
      std::string line;
      int count = 0;
      while (std::getline(lines, line)) {
        if (!blunch::language::parseClockLiteral(line).ok())
          throw std::runtime_error(
              "Template generated an invalid clock formula: " + line);
        ++count;
      }
      if (count < 1 || count > (startup ? 4 : 1))
        throw std::runtime_error(startup ? "Startup needs 1..4 formula lines"
                                         : "Randomize needs one formula line");
      randomTemplateError.clear();
      return result;
    } catch (const std::exception& error) {
      randomTemplateError = error.what();
      WARN("Blunch random templates: %s", error.what());
      return "";
    }
  }
  void randomizeLineForChannel(int channel, int line, bool restoreCursor) {
    StateGuard guard(stateMutex);
    int previousFocusedChannel = focusedChannel;
    focusedChannel = clampChannel(channel);
    std::string program = generateRandomProgram(false);
    if (program.empty()) {
      focusedChannel = previousFocusedChannel;
      return;
    }
    line = std::max(
        0, std::min(line, getLineCount(sequenceEditorState().text) - 1));
    BlunchLineInfo oldLineInfo = getLineInfo(sequenceEditorState().text, line);
    bool cursorWasAtEnd = sequenceEditorState().cursor >= oldLineInfo.end;
    replaceLineText(line, program);
    selectedLine = line;
    BlunchLineInfo newLineInfo = getLineInfo(sequenceEditorState().text, line);
    if (restoreCursor) {
      sequenceEditorState().cursor =
          cursorWasAtEnd ? newLineInfo.end : newLineInfo.begin;
      sequenceEditorState().selection = sequenceEditorState().cursor;
      randomizeCursorRestorePending = true;
      randomizeCursorRestoreLine = line;
      randomizeCursorRestoreAtEnd = cursorWasAtEnd;
    }
    checkedFocusedLineText = program;
    clearSyntaxError();
    executeLine(line, true);
    focusedChannel = previousFocusedChannel;
  }

  void randomizeSelectedLine() {
    randomizeLineForChannel(focusedChannel, selectedLine, true);
  }

  void randomizeActiveChannelsLine() {
    int channel = clampChannel(channelsCursorChannel);
    randomizeLineForChannel(channel, channelOverviewLine(channel), false);
    refreshChannelsEditorState(true);
  }

  void unstageChanges(int channel, int line = -1) {
    StateGuard guard(stateMutex);
    channel = clampChannel(channel);
    auto& next = pendingFormulas[channel];
    if (line < 0)
      next = PendingFormula{};
    else {
      next.lines.erase(line);
      if (next.line == line) next.line = -1;
      if (next.lines.empty()) next = PendingFormula{};
    }
    // Draft and Now are untouched: withdrawing Next must not discard typing.
    refreshChannelsEditorState(true);
    editorViewDirty = true;
  }

  void cancelPendingLine(int line) {
    StateGuard guard(stateMutex);
    int ch = activeContextChannel();
    bool dirty = lineHasDraft(ch, line);
    std::string restored = lineVersion(ch, line, dirty ? NEXT : NOW);
    if (!dirty) {
      pendingEdit().lines.erase(line);
      if (pendingEdit().line == line) pendingEdit().line = -1;
    }
    replaceLineText(line, restored);
    checkedFocusedLineText = restored;
    clearSyntaxError();
  }

  void inspectFocusedLine(int line, bool focusChanged) {
    StateGuard guard(stateMutex);
    (void)focusChanged;
    auto info = getLineInfo(sequenceEditorState().text, line);
    if (info.text == checkedFocusedLineText) return;
    checkedFocusedLineText = info.text;
    std::vector<BlunchProgramStep> program;
    if (isBlankLine(info.text) ||
        parseLineProgram(line, info.begin, info.text, program)) {
      clearSyntaxError();
      if (params[LIVE_APPLY_PARAM].getValue() > .5f) executePage();
    } else
      setSyntaxError(line, lineVersion(activeContextChannel(), line, NEXT));
  }

  void setSyntaxError(int line, const std::string& revertText) {
    if (errorLine != line || errorLineRevertLine != line) {
      errorLineRevertLine = line;
      errorLineRevertText = revertText;
    }
    errorLine = line;
    syntaxError = true;
  }

  void clearSyntaxError() {
    errorLine = -1;
    errorLineRevertLine = -1;
    errorLineRevertText.clear();
    syntaxError = false;
  }

  void acceptNextLine(int ch, int line) {
    auto found = pendingFormulas[ch].lines.find(line);
    if (found == pendingFormulas[ch].lines.end()) return;
    runningLineTexts[ch][line] = found->second.text;
    runningLineUnits[ch][line] = found->second.unit;
    compiledRunning[ch][line] = std::move(found->second);
    pendingFormulas[ch].lines.erase(found);
  }

  void commitPendingLine(bool resetPhase) {
    StateGuard guard(stateMutex);
    int ch = activeContextChannel();
    if (pendingEdit().lines.empty()) return;
    int target = pendingEdit().line;
    bool page = pendingEdit().page;
    bool activeChanged =
        pendingEdit().lines.count(activeSequencer().activeLine) != 0;
    for (const auto& line : pendingEdit().lines) {
      runningLineTexts[ch][line.first] = line.second.text;
      runningLineUnits[ch][line.first] = line.second.unit;
      compiledRunning[ch][line.first] = line.second;
    }
    clearPendingLine();
    if (target < 0) target = activeSequencer().activeLine;
    // Preserve the active row unless the submitted page removed it. A
    // deleted active row must advance to surviving Now text, not stop on a
    // blank ghost row that exists only in the previous running page.
    if (page && isBlankLine(lineVersion(ch, target, NOW))) {
      const auto& running = runningLineTexts[ch];
      auto surviving = running.upper_bound(target);
      bool found = false;
      for (size_t i = 0; i < running.size(); ++i) {
        if (surviving == running.end()) surviving = running.begin();
        if (!isBlankLine(surviving->second)) {
          target = surviving->first;
          found = true;
          break;
        }
        ++surviving;
      }
      if (!found) target = std::max(0, target);
    }
    if (!page || activeChanged) commitLine(target, resetPhase, false);
    clearSyntaxError();
  }

  bool activatePendingLineIfArmed(bool resetPhase) {
    if (pendingEdit().lines.empty()) return false;
    commitPendingLine(resetPhase);
    triggerTokenMovePulse();
    return true;
  }

  bool activatePendingLineAtBoundary(WaitBoundary boundary, bool resetPhase) {
    if (pendingEdit().lines.empty()) return false;
    WaitMode mode = waitMode();
    bool matches = (mode == WAIT_CLOCK && boundary == WAIT_BOUNDARY_CLOCK) ||
                   (mode == WAIT_BLOCK && boundary == WAIT_BOUNDARY_BLOCK) ||
                   (mode == WAIT_LINE && boundary == WAIT_BOUNDARY_LINE) ||
                   (mode == WAIT_PAGE && boundary == WAIT_BOUNDARY_PAGE) ||
                   (mode == WAIT_NEXT_VISIT && boundary == WAIT_BOUNDARY_LINE);
    if (!matches) return false;
    if (pendingEdit().page) {
      int ch = activeContextChannel();
      if (mode == WAIT_LINE || mode == WAIT_NEXT_VISIT)
        return false;  // Apply each line when it is next reached.
      if (mode == WAIT_PAGE) {
        for (const auto& line : pendingEdit().lines) {
          runningLineTexts[ch][line.first] = line.second.text;
          runningLineUnits[ch][line.first] = line.second.unit;
          compiledRunning[ch][line.first] = line.second;
        }
        clearPendingLine();
        bool any = false;
        for (const auto& line : runningLineTexts[ch])
          any |= !isBlankLine(line.second);
        if (!any) {
          activeSequencer().activeLineText.clear();
          activeSequencer().activeProgram.clear();
          stopSequencer(ch, true);
          return true;
        }
        return false;  // Continue naturally into the next page.
      }
      int line = activeSequencer().activeLine;
      if (!pendingEdit().lines.count(line)) return false;
      acceptNextLine(ch, line);
      commitLine(line, resetPhase, false);
      return true;
    }
    return activatePendingLineIfArmed(resetPhase);
  }

  bool activatePendingLineAtExternalClock(int externalClock, bool resetPhase) {
    if (pendingEdit().lines.empty() || externalClock < 0 || externalClock > 3)
      return false;
    WaitMode mode = waitMode();
    if (mode != WAIT_EXTERNAL_W + externalClock) return false;
    return activatePendingLineIfArmed(resetPhase);
  }

  bool shouldDelayExecution() { return waitMode() != WAIT_IMMEDIATE; }

  bool executeLine(int line, bool resetPhase, bool stageOnly = false) {
    StateGuard guard(stateMutex);
    auto info = getLineInfo(sequenceEditorState().text, line);
    StagedLine staged;
    staged.text = info.text;
    staged.unit = defaultNumberUnit;
    if (!isBlankLine(info.text) &&
        !parseLineProgram(line, info.begin, info.text, staged.program)) {
      setSyntaxError(line, lineVersion(activeContextChannel(), line, NEXT));
      return false;
    }
    pendingEdit().lines[line] = std::move(staged);
    pendingEdit().line = stageOnly ? -1 : line;
    pendingEdit().page = stageOnly;
    clearSyntaxError();
    if (!shouldDelayExecution()) commitPendingLine(resetPhase);
    return true;
  }

  bool executePage(int targetLine = -1) {
    StateGuard guard(stateMutex);
    int ch = activeContextChannel();
    std::map<int, StagedLine> changed;
    for (int line = 0; line < layerLineCount(ch); ++line) {
      if (!lineHasDraft(ch, line) && line != targetLine) continue;
      auto info = getLineInfo(sequenceEditorState().text, line);
      StagedLine staged;
      staged.text = info.text;
      staged.unit = defaultNumberUnit;
      if (!isBlankLine(info.text) &&
          !parseLineProgram(line, info.begin, info.text, staged.program)) {
        setSyntaxError(line, lineVersion(ch, line, NEXT));
        return false;  // Validate the whole submission before changing Next.
      }
      changed[line] = std::move(staged);
    }
    for (auto& line : changed)
      pendingEdit().lines[line.first] = std::move(line.second);
    if (pendingEdit().lines.empty()) return true;
    pendingEdit().page = targetLine < 0;
    pendingEdit().line = targetLine;
    clearSyntaxError();
    if (!shouldDelayExecution()) commitPendingLine(targetLine >= 0);
    return true;
  }

  void resetActiveProgram(bool resetPhase) {
    if (activeSequencer().activeProgram.empty()) {
      commitLine(activeSequencer().activeLine, resetPhase, false);
      return;
    }

    activeSequencer().repeatSequenceVisits.erase(activeSequencer().activeLine);
    activeSequencer().resetActiveProgramState(resetPhase);
    resetSeededRandomSerials(activeSequencer());
    applyActiveProgramStep(activeSequencer());
  }

  void resetActiveBlock(bool resetPhase) {
    BlunchSequencerRuntime& seq = activeSequencer();
    if (seq.activeProgram.empty()) {
      commitLine(seq.activeLine, resetPhase, false);
      return;
    }

    seq.activeProgramIndex = std::max(
        0, std::min(seq.activeProgramIndex, (int)seq.activeProgram.size() - 1));
    const BlunchProgramStep& step = seq.activeProgram[seq.activeProgramIndex];
    if (step.hasTotalDurationGroup) {
      for (int i = step.totalDurationGroupStart; i < step.totalDurationGroupEnd;
           ++i)
        seq.resetRepeatSequenceStep(i);
      seq.activeProgramIndex = step.totalDurationGroupStart;
    } else
      seq.resetRepeatSequenceStep(seq.activeProgramIndex);
    seq.activeProgramBeat = 0;
    seq.activeProgramElapsedSeconds = 0.0;
    seq.activeTotalDurationGroupId = -1;
    seq.activeTotalDurationBranchLocal = false;
    seq.activeTotalDurationElapsedSeconds = 0.0;
    seq.activeTotalDurationTicks = 0;
    if (resetPhase) {
      seq.clockPhase = 0.f;
      seq.activeClockRamp = 0.f;
    }
    resetSeededRandomSerials(seq);
    applyActiveProgramStep(seq);
  }

  void resetActiveSequence(bool resetPhase) {
    activeSequencer().repeatSequenceVisits.clear();
    int lineCount = getLineCount(layerPage(activeContextChannel(), NOW));
    for (int line = 0; line < lineCount; line++) {
      BlunchLineInfo lineInfo =
          getLineInfo(layerPage(activeContextChannel(), NOW), line);
      if (isBlankLine(lineInfo.text)) {
        continue;
      }
      commitLine(line, resetPhase, false);
      return;
    }
    resetActiveProgram(resetPhase);
  }

  void sampleStepRepeatArgument(BlunchSequencerRuntime& seq,
                                BlunchProgramStep& step) {
    if (step.repeatIsSequence && !step.repeatSequence.empty()) {
      int eventIndex = step.seededRepeatSerial++;
      size_t sequenceIndex =
          seq.nextRepeatSequenceIndex(step.repeatSequence.size());
      const blunch::language::ClockLiteralAst& repeatItem =
          step.repeatSequence[sequenceIndex];
      step.repeatHighlightBegin = step.sourceLineBegin + repeatItem.range.begin;
      step.repeatHighlightEnd = step.sourceLineBegin + repeatItem.range.end;
      step.repeatHighlightIsOwn = true;

      if (repeatItem.kind == blunch::language::ClockLiteralKind::RandomRange &&
          !repeatItem.randomChoices.empty()) {
        const blunch::language::RandomChoiceAst& choice =
            seededRandomEnabled()
                ? chooseRandomChoice(
                      repeatItem, randomFloatForEvent(seq, SEEDED_RANDOM_REPEAT,
                                                      eventIndex, 0))
                : chooseRandomChoice(repeatItem);
        step.repeatHighlightBegin = step.sourceLineBegin + choice.range.begin;
        step.repeatHighlightEnd = step.sourceLineBegin + choice.range.end;

        if (!step.repeatRandomIsDuration) {
          step.hasDuration = false;
          int sampledRepeat =
              seededRandomEnabled()
                  ? sampleRandomChoiceInteger(
                        choice, randomFloatForEvent(seq, SEEDED_RANDOM_REPEAT,
                                                    eventIndex, 1))
                  : sampleRandomChoiceInteger(choice);
          step.repeat = std::max(1, sampledRepeat);
          step.baseRepeat = step.repeat;
          step.baseHasDuration = step.hasDuration;
          step.baseDurationSeconds = step.durationSeconds;
          step.baseRepeatHighlightBegin = step.repeatHighlightBegin;
          step.baseRepeatHighlightEnd = step.repeatHighlightEnd;
          step.baseRepeatHighlightIsOwn = step.repeatHighlightIsOwn;
          return;
        }

        double sampledValue =
            seededRandomEnabled()
                ? sampleRandomChoiceValue(
                      choice, randomFloatForEvent(seq, SEEDED_RANDOM_REPEAT,
                                                  eventIndex, 1))
                : sampleRandomChoiceValue(choice);
        blunch::language::ClockLiteralAst literal =
            blunch::program::literalForRandomChoice(repeatItem, choice,
                                                    sampledValue);
        blunch::language::EvaluationResult eval =
            blunch::language::evaluateClockLiteral(literal);
        if (eval.ok()) {
          step.hasDuration = true;
          step.durationSeconds = std::max(0.0, eval.spec.periodSeconds);
          step.baseHasDuration = step.hasDuration;
          step.baseDurationSeconds = step.durationSeconds;
          step.baseRepeatHighlightBegin = step.repeatHighlightBegin;
          step.baseRepeatHighlightEnd = step.repeatHighlightEnd;
          step.baseRepeatHighlightIsOwn = step.repeatHighlightIsOwn;
        }
        return;
      }

      if (!step.repeatRandomIsDuration) {
        step.hasDuration = false;
        step.repeat = std::max(1, (int)std::round(repeatItem.value));
        step.baseRepeat = step.repeat;
        step.baseHasDuration = step.hasDuration;
        step.baseDurationSeconds = step.durationSeconds;
        step.baseRepeatHighlightBegin = step.repeatHighlightBegin;
        step.baseRepeatHighlightEnd = step.repeatHighlightEnd;
        step.baseRepeatHighlightIsOwn = step.repeatHighlightIsOwn;
        return;
      }

      blunch::language::EvaluationResult eval =
          blunch::language::evaluateClockLiteral(repeatItem);
      if (eval.ok()) {
        step.hasDuration = true;
        step.durationSeconds = std::max(0.0, eval.spec.periodSeconds);
        step.baseHasDuration = step.hasDuration;
        step.baseDurationSeconds = step.durationSeconds;
        step.baseRepeatHighlightBegin = step.repeatHighlightBegin;
        step.baseRepeatHighlightEnd = step.repeatHighlightEnd;
        step.baseRepeatHighlightIsOwn = step.repeatHighlightIsOwn;
      }
      return;
    }

    if (!step.repeatIsRandom || step.repeatRandom.randomChoices.empty()) {
      return;
    }

    int eventIndex = seededRandomEventIndex(seq, step, SEEDED_RANDOM_REPEAT);
    const blunch::language::RandomChoiceAst& choice =
        seededRandomEnabled()
            ? chooseRandomChoice(
                  step.repeatRandom,
                  randomFloatForEvent(seq, SEEDED_RANDOM_REPEAT, eventIndex, 0))
            : chooseRandomChoice(step.repeatRandom);
    step.repeatHighlightBegin = step.sourceLineBegin + choice.range.begin;
    step.repeatHighlightEnd = step.sourceLineBegin + choice.range.end;

    if (!step.repeatRandomIsDuration) {
      step.hasDuration = false;
      int sampledRepeat =
          seededRandomEnabled()
              ? sampleRandomChoiceInteger(
                    choice, randomFloatForEvent(seq, SEEDED_RANDOM_REPEAT,
                                                eventIndex, 1))
              : sampleRandomChoiceInteger(choice);
      step.repeat = std::max(1, sampledRepeat);
      step.baseRepeat = step.repeat;
      step.baseHasDuration = step.hasDuration;
      step.baseDurationSeconds = step.durationSeconds;
      step.baseRepeatHighlightBegin = step.repeatHighlightBegin;
      step.baseRepeatHighlightEnd = step.repeatHighlightEnd;
      step.baseRepeatHighlightIsOwn = step.repeatHighlightIsOwn;
      return;
    }

    double sampledValue =
        seededRandomEnabled()
            ? sampleRandomChoiceValue(
                  choice,
                  randomFloatForEvent(seq, SEEDED_RANDOM_REPEAT, eventIndex, 1))
            : sampleRandomChoiceValue(choice);
    blunch::language::ClockLiteralAst literal =
        blunch::program::literalForRandomChoice(step.repeatRandom, choice,
                                                sampledValue);
    blunch::language::EvaluationResult eval =
        blunch::language::evaluateClockLiteral(literal);
    if (eval.ok()) {
      step.hasDuration = true;
      step.durationSeconds = std::max(0.0, eval.spec.periodSeconds);
      step.baseHasDuration = step.hasDuration;
      step.baseDurationSeconds = step.durationSeconds;
      step.baseRepeatHighlightBegin = step.repeatHighlightBegin;
      step.baseRepeatHighlightEnd = step.repeatHighlightEnd;
      step.baseRepeatHighlightIsOwn = step.repeatHighlightIsOwn;
    }
  }

  void sampleTotalDurationGroup(BlunchSequencerRuntime& seq, int stepIndex) {
    if (seq.activeProgram.empty()) {
      return;
    }

    BlunchProgramStep& step = seq.activeProgram[stepIndex];
    if (!step.totalDurationIsRandom ||
        step.totalDurationRandom.randomChoices.empty()) {
      return;
    }

    int eventIndex =
        seededRandomEventIndex(seq, step, SEEDED_RANDOM_TOTAL_DURATION);
    const blunch::language::RandomChoiceAst& choice =
        seededRandomEnabled()
            ? chooseRandomChoice(
                  step.totalDurationRandom,
                  randomFloatForEvent(seq, SEEDED_RANDOM_TOTAL_DURATION,
                                      eventIndex, 0))
            : chooseRandomChoice(step.totalDurationRandom);
    bool suffixHasUnit = step.totalDurationRandom.unitRange.end >
                         step.totalDurationRandom.unitRange.begin;
    bool selectedIsDuration =
        blunch::program::randomChoiceHasExplicitUnit(choice) || suffixHasUnit;

    bool selectedIsTickCount = !selectedIsDuration;
    int selectedTicks = 1;
    float selectedSeconds = 0.f;
    if (selectedIsTickCount) {
      int sampledTicks =
          seededRandomEnabled()
              ? sampleRandomChoiceInteger(
                    choice,
                    randomFloatForEvent(seq, SEEDED_RANDOM_TOTAL_DURATION,
                                        eventIndex, 1))
              : sampleRandomChoiceInteger(choice);
      selectedTicks = std::max(1, sampledTicks);
    } else {
      double sampledValue =
          seededRandomEnabled()
              ? sampleRandomChoiceValue(
                    choice,
                    randomFloatForEvent(seq, SEEDED_RANDOM_TOTAL_DURATION,
                                        eventIndex, 1))
              : sampleRandomChoiceValue(choice);
      blunch::language::ClockLiteralAst literal =
          blunch::program::literalForRandomChoice(step.totalDurationRandom,
                                                  choice, sampledValue);
      blunch::language::EvaluationResult eval =
          blunch::language::evaluateClockLiteral(literal);
      if (eval.ok()) {
        selectedSeconds = std::max(0.0, eval.spec.periodSeconds);
      }
    }

    int begin = step.totalDurationGroupStart;
    int end = step.totalDurationGroupEnd;
    for (int i = begin; i < end; i++) {
      seq.activeProgram[i].totalDurationIsTickCount = selectedIsTickCount;
      seq.activeProgram[i].totalDurationTicks = selectedTicks;
      seq.activeProgram[i].totalDurationSeconds = selectedSeconds;
      seq.activeProgram[i].totalDurationHighlightBegin =
          seq.activeProgram[i].sourceLineBegin + choice.range.begin;
      seq.activeProgram[i].totalDurationHighlightEnd =
          seq.activeProgram[i].sourceLineBegin + choice.range.end;
      seq.activeProgram[i].baseTotalDurationIsTickCount = selectedIsTickCount;
      seq.activeProgram[i].baseTotalDurationTicks = selectedTicks;
      seq.activeProgram[i].baseTotalDurationSeconds = selectedSeconds;
      seq.activeProgram[i].baseTotalDurationHighlightBegin =
          seq.activeProgram[i].totalDurationHighlightBegin;
      seq.activeProgram[i].baseTotalDurationHighlightEnd =
          seq.activeProgram[i].totalDurationHighlightEnd;
    }
  }

  void applyRandomChoiceModifiers(
      BlunchProgramStep& step, const blunch::language::RandomChoiceAst& choice,
      int stepIndex) {
    if (choice.hasRepeatModifier) {
      step.repeat = std::max(1, choice.repeat);
      step.repeatExternalClockInput =
          choice.repeatUsesExternalClock
              ? externalClockInputIndex(choice.repeatExternalClock)
              : -1;
      step.hasDuration = choice.repeatIsDuration;
      step.durationSeconds =
          choice.repeatIsDuration
              ? (float)std::max(0.0, choice.repeatDurationSeconds)
              : 0.f;
      step.repeatHighlightBegin =
          step.sourceLineBegin + choice.repeatValueRange.begin;
      step.repeatHighlightEnd =
          step.sourceLineBegin + choice.repeatValueRange.end;
      step.repeatHighlightIsOwn = true;
    }

    if (!choice.hasTotalDurationModifier || step.baseHasTotalDurationGroup ||
        step.baseRepeat > 1 || step.baseHasDuration || step.repeatIsRandom ||
        step.repeatIsSequence) {
      return;
    }

    step.hasTotalDurationGroup = true;
    step.totalDurationBranchLocal = true;
    step.totalDurationGroupId = stepIndex;
    step.totalDurationGroupStart = stepIndex;
    step.totalDurationGroupEnd = stepIndex + 1;
    step.totalDurationIsRandom = false;
    step.totalDurationIsTickCount = choice.totalDurationIsTickCount;
    step.totalDurationTicks = choice.totalDurationTicks;
    step.totalDurationExternalClockInput =
        choice.totalDurationUsesExternalClock
            ? externalClockInputIndex(choice.totalDurationExternalClock)
            : -1;
    step.totalDurationSeconds =
        choice.totalDurationIsTickCount
            ? 0.f
            : (float)std::max(0.0, choice.totalDurationSeconds);
    step.totalDurationHighlightBegin =
        step.sourceLineBegin + choice.totalDurationValueRange.begin;
    step.totalDurationHighlightEnd =
        step.sourceLineBegin + choice.totalDurationValueRange.end;
  }

  void applyActiveProgramStep(BlunchSequencerRuntime& seq) {
    if (seq.activeProgram.empty()) {
      return;
    }

    seq.activeProgramIndex = std::max(
        0, std::min(seq.activeProgramIndex, (int)seq.activeProgram.size() - 1));
    BlunchProgramStep& step = seq.activeProgram[seq.activeProgramIndex];
    // A counted/timed block starts a pattern; an enclosing # scope owns
    // the pattern boundary while its inner blocks cycle.
    bool insideGroup =
        step.baseHasTotalDurationGroup &&
        seq.activeTotalDurationGroupId == step.baseTotalDurationGroupId &&
        !seq.activeTotalDurationBranchLocal;
    if (!insideGroup && allowSeedGrace && inputs[SEED_CV_INPUT].isConnected()) {
      seq.seedGraceRemaining = 1e-3f;
      seq.seedGraceElapsed = seq.seedGraceProgramCarry =
          seq.seedGraceTotalCarry = 0.;
      seq.activeProgramElapsedSeconds = 0.;
      seq.activeTotalDurationElapsedSeconds = 0.;
      seq.activeTotalDurationGroupId = -1;
      seq.clockHigh = false;
      seq.clockStartHighPending = false;
      clockOutputPulses[activeContextChannel()].reset();
      return;
    }
    if (!insideGroup) resetSeededRandomSerials(seq);
    seq.nestedChoiceTicks = 0;
    seq.nestedChoiceSeconds = 0.f;
    seq.nestedChoiceExternalClock = -1;
    sampleStepRepeatArgument(seq, step);
    refreshActiveClockSpecForStep(seq);
    blunch::sequencer::syncActiveHighlightFromStep(seq);
    seq.activeProgramElapsedSeconds = 0.0;
    if (step.hasTotalDurationGroup) {
      if (seq.activeTotalDurationGroupId != step.totalDurationGroupId ||
          seq.activeTotalDurationBranchLocal != step.totalDurationBranchLocal) {
        seq.activeTotalDurationGroupId = step.totalDurationGroupId;
        seq.activeTotalDurationBranchLocal = step.totalDurationBranchLocal;
        seq.activeTotalDurationElapsedSeconds = 0.0;
        seq.activeTotalDurationTicks = 0;
        seq.activeTotalDurationStepBeat = 0;
        sampleTotalDurationGroup(seq, seq.activeProgramIndex);
      }
    } else {
      seq.activeTotalDurationGroupId = -1;
      seq.activeTotalDurationBranchLocal = false;
      seq.activeTotalDurationElapsedSeconds = 0.0;
      seq.activeTotalDurationTicks = 0;
      seq.activeTotalDurationStepBeat = 0;
    }
    scheduleTokenStartTick(seq);
    chooseActiveStepPlayback(seq);
  }

  static int externalClockInputIndex(char clock) {
    switch (clock) {
      case 'w':
        return 0;
      case 'x':
        return 1;
      case 'y':
        return 2;
      case 'z':
        return 3;
      default:
        return -1;
    }
  }

  int activeExternalClockInput(const BlunchSequencerRuntime& seq) const {
    return blunch::sequencer::activeExternalClockInput(seq);
  }

  int activeRepeatExternalClockInput(const BlunchSequencerRuntime& seq) const {
    return blunch::sequencer::activeRepeatExternalClockInput(seq);
  }

  int activeTotalDurationExternalClockInput(
      const BlunchSequencerRuntime& seq) const {
    return blunch::sequencer::activeTotalDurationExternalClockInput(seq);
  }

  bool activeStepUsesExternalClock() const {
    return blunch::sequencer::activeStepUsesExternalClock(activeSequencer());
  }

  float getTimeScale() {
    return computerscare::blunch::timeScaleWithCv(
        params[SPEED_OF_TIME_PARAM].getValue(),
        inputs[TIME_CV_INPUT].getVoltage());
  }

  void advanceActiveProgramBeat(BlunchSequencerRuntime& seq,
                                bool countTotalTick = true) {
    if (seq.activeProgram.empty()) {
      return;
    }

    BlunchProgramStep& step = seq.activeProgram[seq.activeProgramIndex];
    if (countTotalTick && advanceActiveTotalTickCount(seq)) {
      return;
    }

    if (seq.nestedChoiceTicks > 0) {
      if (seq.nestedChoiceExternalClock >= 0 || --seq.nestedChoiceTicks > 0) {
        chooseActiveStepPlayback(seq);
        return;
      }
    }
    if (seq.nestedChoiceSeconds > 0.f) {
      chooseActiveStepPlayback(seq);
      return;
    }
    bool branchLocalTotalDuration = isBranchLocalTotalDuration(step);
    if (branchLocalTotalDuration) {
      chooseActiveStepPlayback(seq);
      return;
    }
    if (step.hasDuration) {
      refreshActiveClockSpecForStep(seq);
      blunch::sequencer::syncActiveHighlightFromStep(seq);
      chooseActiveStepPlayback(seq);
      return;
    }

    if (!blunch::sequencer::activeClockTickAdvancesStepRepeat(seq)) {
      if (blunch::sequencer::advanceRepeatWithinTotalDurationGroup(seq)) {
        refreshActiveClockSpecForStep(seq);
        blunch::sequencer::syncActiveHighlightFromStep(seq);
        chooseActiveStepPlayback(seq);
        return;
      }
      if (blunch::sequencer::advanceWithinTotalDurationGroup(seq)) {
        applyActiveProgramStep(seq);
        triggerTokenMovePulse();
        return;
      }
      refreshActiveClockSpecForStep(seq);
      blunch::sequencer::syncActiveHighlightFromStep(seq);
      chooseActiveStepPlayback(seq);
      return;
    }

    seq.activeProgramBeat++;
    if (seq.activeProgramBeat >= step.repeat) {
      advanceActiveProgramStep(seq);
    } else {
      refreshActiveClockSpecForStep(seq);
      blunch::sequencer::syncActiveHighlightFromStep(seq);
      chooseActiveStepPlayback(seq);
    }
  }

  void advanceActiveProgramDuration(BlunchSequencerRuntime& seq,
                                    float sampleTime) {
    if (seq.seedGraceRemaining > 0.f) return;
    if (blunch::sequencer::advanceProgramDuration(seq, sampleTime)) {
      double elapsedCarry = seq.activeProgramElapsedSeconds;
      advanceActiveProgramStep(seq);
      if (seq.seedGraceRemaining > 0.f)
        seq.seedGraceProgramCarry = elapsedCarry;
      else
        seq.activeProgramElapsedSeconds += elapsedCarry;
    }
  }

  bool advanceActiveTotalDuration(BlunchSequencerRuntime& seq,
                                  float sampleTime) {
    if (seq.seedGraceRemaining > 0.f || seq.activeProgram.empty()) return false;
    int groupStart =
        seq.activeProgram[seq.activeProgramIndex].totalDurationGroupStart;
    if (!blunch::sequencer::advanceTotalDuration(seq, sampleTime)) {
      return false;
    }
    double elapsedCarry = seq.activeTotalDurationElapsedSeconds;
    if (params[BLOCK_SCAN_PARAM].getValue() > .5f &&
        !autoBlockAdvanceEnabled()) {
      seq.activeProgramIndex = groupStart;
      applyActiveProgramStep(seq);
      return true;
    }
    finishActiveTotalDurationGroup(seq);
    if (!seq.activeProgram.empty() && seq.activeProgramIndex >= 0 &&
        seq.activeProgramIndex < (int)seq.activeProgram.size() &&
        seq.activeProgram[seq.activeProgramIndex].hasTotalDurationGroup &&
        !seq.activeProgram[seq.activeProgramIndex].totalDurationIsTickCount) {
      if (seq.seedGraceRemaining > 0.f)
        seq.seedGraceTotalCarry = elapsedCarry;
      else
        seq.activeTotalDurationElapsedSeconds += elapsedCarry;
    }
    return true;
  }

  bool advanceActiveTotalTickCount(BlunchSequencerRuntime& seq) {
    if (seq.activeProgram.empty()) return false;
    int groupStart =
        seq.activeProgram[seq.activeProgramIndex].totalDurationGroupStart;
    if (!blunch::sequencer::advanceTotalTickCount(seq)) {
      return false;
    }
    if (params[BLOCK_SCAN_PARAM].getValue() > .5f &&
        !autoBlockAdvanceEnabled()) {
      seq.activeProgramIndex = groupStart;
      applyActiveProgramStep(seq);
      return true;
    }
    finishActiveTotalDurationGroup(seq);
    return true;
  }

  void finishActiveTotalDurationGroup(BlunchSequencerRuntime& seq) {
    if (activatePendingLineAtBoundary(WAIT_BOUNDARY_BLOCK, true)) {
      return;
    }

    if (scanActiveBlock(
            seq, seq.activeProgramIndex >= (int)seq.activeProgram.size()))
      return;
    if (seq.activeProgramIndex >= (int)seq.activeProgram.size()) {
      seq.activeProgramIndex = 0;
      bool movedLine = handleLineCycleEnd();
      if (movedLine || seq.activeProgram.size() > 1) {
        triggerTokenMovePulse();
      }
    } else {
      applyActiveProgramStep(seq);
      triggerTokenMovePulse();
    }
  }

  bool autoBlockAdvanceEnabled() {
    return (int)std::round(params[AUTO_BLOCK_ADVANCE_PARAM].getValue()) == 1;
  }

  void repeatActiveProgramStep(BlunchSequencerRuntime& seq) {
    blunch::sequencer::repeatProgramStep(seq);
    applyActiveProgramStep(seq);
  }

  void advanceActiveProgramStep(BlunchSequencerRuntime& seq,
                                bool forceAdvance = false) {
    if (seq.activeProgram.empty()) {
      return;
    }

    if (!forceAdvance && !autoBlockAdvanceEnabled()) {
      repeatActiveProgramStep(seq);
      return;
    }

    bool hadMultipleSteps = seq.activeProgram.size() > 1;
    const BlunchProgramStep& currentStep =
        seq.activeProgram[seq.activeProgramIndex];
    seq.activeProgramBeat = 0;
    if (activatePendingLineAtBoundary(WAIT_BOUNDARY_BLOCK, true)) {
      return;
    }

    if (scanActiveBlock(
            seq, seq.activeProgramIndex + 1 >= int(seq.activeProgram.size())))
      return;
    seq.activeProgramIndex++;
    bool skipOwnDuration = resolvingProbabilitySkips &&
                           (isBranchLocalTotalDuration(currentStep) ||
                            currentStep.totalDurationGroupEnd -
                                    currentStep.totalDurationGroupStart ==
                                1);
    if (currentStep.hasTotalDurationGroup && !skipOwnDuration &&
        seq.activeProgramIndex >= currentStep.totalDurationGroupEnd) {
      seq.activeProgramIndex = currentStep.totalDurationGroupStart;
      applyActiveProgramStep(seq);
      if (hadMultipleSteps) {
        triggerTokenMovePulse();
      }
      return;
    }

    if (seq.activeProgramIndex >= (int)seq.activeProgram.size()) {
      seq.activeProgramIndex = 0;
      bool movedLine = handleLineCycleEnd();
      if (movedLine || hadMultipleSteps) {
        triggerTokenMovePulse();
      }
    } else {
      applyActiveProgramStep(seq);
      triggerTokenMovePulse();
    }
  }

  bool handleLineCycleEnd() {
    triggerLineCyclePulse();
    if (activatePendingLineAtBoundary(WAIT_BOUNDARY_LINE, true)) {
      return true;
    }

    if (autoLineAdvanceEnabled()) {
      if (!moveToNextLine(false, false)) {
        applyActiveProgramStep(activeSequencer());
        return false;
      }
      return true;
    }

    int ch = activeContextChannel(), line = activeSequencer().activeLine;
    if ((waitMode() == WAIT_NEXT_VISIT) && pendingEdit().lines.count(line)) {
      acceptNextLine(ch, line);
      commitLine(line, false, false);
      return true;
    }
    applyActiveProgramStep(activeSequencer());
    return false;
  }

  int scanIndex(int param, int count) {
    int source = int(std::round(params[param].getValue())) - 1;
    if (source < 0 || source > 3 || count <= 0) return -1;
    auto& input = inputs[EXTERNAL_CLOCK_W_INPUT + source];
    int ch = activeContextChannel();
    float voltage = input.getVoltage(input.getChannels() == 1 ? 0 : ch);
    if (!std::isfinite(voltage)) voltage = 0.f;
    return std::min(count - 1, int(clamp(voltage, 0.f, 10.f) * count / 10.f));
  }
  bool scanActiveBlock(BlunchSequencerRuntime& seq, bool lineEnded) {
    if (int(params[BLOCK_SCAN_PARAM].getValue()) == 0) return false;
    if (lineEnded) {
      seq.activeProgramIndex = 0;
      handleLineCycleEnd();
    }
    int index = scanIndex(BLOCK_SCAN_PARAM, int(seq.activeProgram.size()));
    if (index < 0) return false;
    seq.activeProgramIndex = index;
    seq.activeProgramBeat = 0;
    seq.activeProgramElapsedSeconds = 0.;
    seq.activeTotalDurationGroupId = -1;
    seq.activeTotalDurationElapsedSeconds = 0.;
    seq.activeTotalDurationTicks = 0;
    applyActiveProgramStep(seq);
    triggerTokenMovePulse();
    return true;
  }

  bool moveToNextLine(bool resetPhase, bool emitTokenMove = true) {
    const auto& running = runningLineTexts[activeContextChannel()];
    int lineCount = running.empty() ? getLineCount(sequenceEditorState().text)
                                    : running.rbegin()->first + 1;
    if (pendingEdit().page && (waitMode() != WAIT_PAGE) &&
        !pendingEdit().lines.empty())
      lineCount = std::max(lineCount, pendingEdit().lines.rbegin()->first + 1);
    if (lineCount <= 0) return false;

    int scan = scanIndex(LINE_SCAN_PARAM, lineCount);
    bool wrapped = false;
    int previousLine = activeSequencer().activeLine;
    int previousHighlightBegin = activeSequencer().activeHighlightBegin;
    int previousHighlightEnd = activeSequencer().activeHighlightEnd;
    for (int offset = 1; offset <= lineCount; offset++) {
      int nextLine =
          scan >= 0 ? scan + offset - 1 : activeSequencer().activeLine + offset;
      if (nextLine >= lineCount) {
        nextLine %= lineCount;
        wrapped = true;
      }

      if (wrapped &&
          activatePendingLineAtBoundary(WAIT_BOUNDARY_PAGE, resetPhase)) {
        triggerWrapPulse();
        return true;
      }
      BlunchLineInfo lineInfo =
          getLineInfo(sequenceEditorState().text, nextLine);
      if (pendingEdit().page && (waitMode() != WAIT_PAGE))
        acceptNextLine(activeContextChannel(), nextLine);
      auto submitted = running.find(nextLine);
      if (submitted == running.end()) continue;
      lineInfo.text = submitted->second;
      if (isBlankLine(lineInfo.text)) {
        continue;
      }

      if (!commitLine(nextLine, resetPhase, false)) {
        return false;
      }

      if (emitTokenMove &&
          (activeSequencer().activeLine != previousLine ||
           activeSequencer().activeHighlightBegin != previousHighlightBegin ||
           activeSequencer().activeHighlightEnd != previousHighlightEnd)) {
        triggerTokenMovePulse();
      }
      if (wrapped) {
        triggerWrapPulse();
      }
      return true;
    }

    return false;
  }

  void chooseActiveStepPlayback(BlunchSequencerRuntime& seq) {
    if (seq.activeProgram.empty()) {
      blunch::sequencer::chooseStepPlayback(seq, random::uniform());
      return;
    }
    BlunchProgramStep& step = seq.activeProgram[seq.activeProgramIndex];
    int eventIndex =
        seededRandomEventIndex(seq, step, SEEDED_RANDOM_PROBABILITY);
    blunch::sequencer::chooseStepPlayback(
        seq,
        randomFloatForEvent(seq, SEEDED_RANDOM_PROBABILITY, eventIndex, 0));
    if (!seq.activeStepSkipped || resolvingProbabilitySkips) return;
    // Traverse failed blocks synchronously, without recursion or consuming
    // their clock interval. Bound the work even when every block skips.
    resolvingProbabilitySkips = true;
    bool savedGrace = allowSeedGrace;
    allowSeedGrace = false;
    int limit = std::min(256, std::max(32, int(seq.activeProgram.size()) * 2));
    for (int i = 0;
         i < limit && seq.activeStepSkipped && !seq.activeProgram.empty();
         ++i) {
      advanceActiveProgramStep(seq, true);
    }
    allowSeedGrace = savedGrace;
    resolvingProbabilitySkips = false;
  }

  void refreshActiveClockSpecForStep(BlunchSequencerRuntime& seq) {
    if (seq.activeProgram.empty()) {
      return;
    }

    if (seq.nestedChoiceTicks > 0 || seq.nestedChoiceSeconds > 0.f) return;
    BlunchProgramStep& step = seq.activeProgram[seq.activeProgramIndex];
    restoreBaseStepState(step);
    if (!step.hasRandomValue) {
      seq.activeClockSpec = step.spec;
      return;
    }

    const blunch::language::RandomChoiceAst* selectedChoice = NULL;
    double minValue = step.literal.minValue;
    double maxValue = step.literal.maxValue;
    int eventIndex = seededRandomEventIndex(seq, step, SEEDED_RANDOM_CLOCK);
    if (!step.literal.randomChoices.empty()) {
      float choiceRandom =
          randomFloatForEvent(seq, SEEDED_RANDOM_CLOCK, eventIndex, 0);
      size_t choiceIndex =
          std::min((size_t)(choiceRandom * step.literal.randomChoices.size()),
                   step.literal.randomChoices.size() - 1);
      const blunch::language::RandomChoiceAst& choice =
          step.literal.randomChoices[choiceIndex];
      selectedChoice = &choice;
      step.isRest = step.baseIsRest || choice.restChoice;
      if (choice.probabilityRange.end > choice.probabilityRange.begin) {
        step.probability = std::max(0, std::min(100, choice.probability));
        step.skipOnMiss = choice.skipOnMiss;
      }
      step.highlightBegin = step.sourceLineBegin + choice.range.begin;
      step.highlightEnd = step.sourceLineBegin + choice.range.end;
      if (blunch::program::randomChoiceIsExternalClock(choice)) {
        step.externalClockInput = externalClockInputIndex(choice.externalClock);
        if (blunch::program::randomChoiceHasModifiers(choice)) {
          applyRandomChoiceModifiers(step, choice, seq.activeProgramIndex);
        }
        seq.activeClockSpec = step.spec;
        return;
      }
      step.externalClockInput = -1;
      minValue = step.literal.randomChoices[choiceIndex].minValue;
      maxValue = step.literal.randomChoices[choiceIndex].maxValue;
    }
    double lowValue = std::min(minValue, maxValue);
    double highValue = std::max(minValue, maxValue);
    double sampledValue = lowValue;
    if (highValue > lowValue) {
      sampledValue = lowValue + randomFloatForEvent(seq, SEEDED_RANDOM_CLOCK,
                                                    eventIndex, 1) *
                                    (highValue - lowValue);
    }

    blunch::language::ClockLiteralAst sampledLiteral =
        selectedChoice ? blunch::program::literalForRandomChoice(
                             step.literal, *selectedChoice, sampledValue)
                       : step.literal;
    blunch::language::EvaluationResult eval =
        selectedChoice ? blunch::language::evaluateClockLiteral(sampledLiteral)
                       : blunch::language::evaluateClockLiteralWithValue(
                             sampledLiteral, sampledValue);
    if (eval.ok()) {
      seq.activeClockSpec = eval.spec;
    } else {
      seq.activeClockSpec = step.spec;
    }
    if (selectedChoice &&
        blunch::program::randomChoiceHasModifiers(*selectedChoice)) {
      applyRandomChoiceModifiers(step, *selectedChoice, seq.activeProgramIndex);
      if (selectedChoice->hasTotalDurationModifier &&
          (step.baseHasTotalDurationGroup || step.baseRepeat > 1 ||
           step.baseHasDuration || step.repeatIsRandom ||
           step.repeatIsSequence)) {
        if (selectedChoice->totalDurationIsTickCount) {
          seq.nestedChoiceTicks = selectedChoice->totalDurationTicks;
          seq.nestedChoiceExternalClock =
              selectedChoice->totalDurationUsesExternalClock
                  ? externalClockInputIndex(
                        selectedChoice->totalDurationExternalClock)
                  : -1;
        } else
          seq.nestedChoiceSeconds = selectedChoice->totalDurationSeconds;
      }
    }
  }

  void scheduleTokenStartTick(BlunchSequencerRuntime& seq) {
    seq.scheduleTokenStartTick();
  }

  bool nextClockGateHigh(BlunchSequencerRuntime& seq) {
    bool starting = seq.clockStartHighPending;
    bool high = blunch::sequencer::nextClockGateHigh(
        seq, activeExternalClockInput(seq) >= 0);
    if (starting && !seq.clockStartHighPending) {
      seq.clockPhase += seq.seedGraceClockCatchup * seq.activeClockSpec.hz;
      seq.seedGraceClockCatchup = 0.;
    }
    return high;
  }

  bool getActiveRepeatProgressHighlight(int& begin, int& end, float& progress) {
    int unusedSegments = 0;
    return getActiveRepeatProgressHighlight(begin, end, progress,
                                            unusedSegments);
  }

  bool getActiveRepeatProgressHighlight(int& begin, int& end, float& progress,
                                        int& segments) {
    blunch::sequencer::TimingScopeProgress highlight;
    if (!blunch::sequencer::getActiveRepeatProgressHighlight(activeSequencer(),
                                                             highlight)) {
      return false;
    }

    begin = highlight.begin;
    end = highlight.end;
    progress = highlight.progress;
    segments = highlight.segments;
    return true;
  }
};

static bool blunchShortcutHelpHeld() {
  return APP->window && APP->window->win &&
         glfwGetKey(APP->window->win, GLFW_KEY_GRAVE_ACCENT) == GLFW_PRESS &&
         (APP->window->getMods() & RACK_MOD_MASK) == 0;
}

std::string BlunchGateLengthParamQuantity::getString() {
  auto* m = dynamic_cast<ComputerscareBlunch*>(module);
  float value = m ? m->effectiveGateLength(0) : getValue();
  return value < 0.f ? "Gate length: Trigger"
                     : string::f("Gate length: %.0f%%", value);
}

struct BlunchStateLock {
  std::unique_lock<std::recursive_mutex> guard;
  explicit BlunchStateLock(ComputerscareBlunch* module) {
    if (module)
      guard = std::unique_lock<std::recursive_mutex>(module->stateMutex);
  }
};

static float blunchPendingPulse() {
  return .35f + .55f * (.5f + .5f * std::sin(float(rack::system::getTime()) *
                                             2.f * float(M_PI) / 2.4f));
}

struct BlunchTextEditor : ComputerscareTextEditor {
  std::function<void()> settingsRequested;
  void step() override {
    BlunchStateLock stateGuard(module);
    ComputerscareTextEditor::step();
  }
  void draw(const DrawArgs& args) override {
    BlunchStateLock stateGuard(module);
    const auto& palette = computerscare::text_editor::editorTheme(
        module ? module->editorTheme : 0);
    std::vector<std::pair<float, float>> pendingRows, draftRows;
    struct WallRow {
      float top, bottom, flash;
      bool selected;
    };
    std::vector<WallRow> wallRows;
    if (module) {
      auto font = loadEditorFont();
      if (font) {
        nvgSave(args.vg);
        nvgScale(args.vg, getFontScaleX(), getFontScaleY());
        applyTextStyle(args.vg, font);
        auto layout = ComputerscareTextEditorLayout::build(
            args.vg, text, getScaledBoxSize(), style);
        nvgRestore(args.vg);
        for (size_t i = 0; i < layout.rows.size(); ++i) {
          const auto& row = layout.rows[i];
          bool all = module->showingChannelsView();
          int ch = all ? int(i) : module->focusedChannel;
          int line = int(std::count(
              text.begin(),
              text.begin() + std::min(row.begin, int(text.size())), '\n'));
          if (ch < ComputerscareBlunch::MAX_POLY_CHANNELS) {
            bool selected =
                all ? (module->controlSelection.targets() & (1u << ch)) != 0
                    : row.begin <= cursor && cursor <= row.end;
            float flash =
                module->channelPlaying(ch) &&
                        (all || line == module->sequencers[ch].activeLine)
                    ? clamp(module->sequencers[ch].activeClockDisplayPulse, 0.f,
                            1.f)
                    : 0.f;
            wallRows.push_back({row.top * getFontScaleY(),
                                row.bottom * getFontScaleY(), flash, selected});
            if (all ? module->channelHasNext(ch)
                    : module->pendingFormulas[ch].lines.count(line) != 0)
              pendingRows.emplace_back(row.top * getFontScaleY(),
                                       row.bottom * getFontScaleY());
            if (all ? module->channelHasDraft(ch)
                    : module->lineHasDraft(ch, line))
              draftRows.emplace_back(row.top * getFontScaleY(),
                                     row.bottom * getFontScaleY());
          }
        }
      }
    }
    phlooper::drawDisplayFrame(args.vg, box.size, -1.f, -1.f, 1.f, 6.5f);
    for (const auto& row : wallRows)
      if (row.selected)
        phlooper::drawDisplayWallIndicator(args.vg, box.size, row.top,
                                           row.bottom, palette.wall, 1.f, 6.5f);
    for (const auto& row : wallRows)
      if (row.flash > .001f) {
        NVGcolor color =
            row.selected ? nvgLerpRGBA(palette.wall, palette.yellow, row.flash)
                         : nvgRGBAf(palette.green.r, palette.green.g,
                                    palette.green.b, row.flash);
        phlooper::drawDisplayWallIndicator(args.vg, box.size, row.top,
                                           row.bottom, color, 1.f, 6.5f);
      }
    ComputerscareTextEditor::draw(args);
    // Draw after the editor background, on the wall's inner/right edge.
    // A small intrusion into the glass keeps edits visible beside row focus.
    const NVGcolor editColor =
        nvgTransRGBAf(palette.yellow, blunchPendingPulse());
    auto drawEditMarker = [&](const std::pair<float, float>& row) {
      float top = clamp(row.first, 0.f, box.size.y),
            bottom = clamp(row.second, 0.f, box.size.y);
      if (bottom <= top) return;
      nvgBeginPath(args.vg);
      nvgMoveTo(args.vg, -.6f, top + 1.f);
      nvgLineTo(args.vg, 2.4f, top);
      nvgLineTo(args.vg, 2.7f, bottom - 1.f);
      nvgLineTo(args.vg, -.4f, bottom);
      nvgClosePath(args.vg);
      nvgFillColor(args.vg, editColor);
      nvgFill(args.vg);
    };
    for (const auto& row : pendingRows) drawEditMarker(row);
    for (const auto& row : draftRows)
      if (std::find(pendingRows.begin(), pendingRows.end(), row) ==
          pendingRows.end())
        drawEditMarker(row);
  }
  void drawLayer(const DrawArgs& args, int layer) override {
    BlunchStateLock stateGuard(module);
    updatePolicy();
    ComputerscareTextEditor::drawLayer(args, layer);
  }
  ComputerscareBlunch* module = nullptr;
  void updatePolicy() {
    readOnly =
        module && (module->visibleLayer() != ComputerscareBlunch::DRAFT ||

                   blunchShortcutHelpHeld() ||
                   (module->showingChannelsView() &&
                    !module->channelsEditorEditingEnabled(getCursorLine())));
    hideCursor = readOnly;
  }
  bool selectingRows = false;
  int rowAt(Vec position) {
    return clamp(
        getAllViewTextPositionForOffset(
            text, clamp(getTextPosition(position), 0, int(text.size())))
            .line,
        0, 15);
  }
  void selectRow(int row, bool extend) {
    if (extend)
      module->controlSelection.moveTo(row, true);
    else
      module->controlSelection.selectOnly(row);
    module->channelsCursorChannel = row;
  }
  bool clipboardKey(const SelectKeyEvent& e) {
    if (!module || (e.mods & RACK_MOD_MASK) != RACK_MOD_CTRL ||
        (e.action != GLFW_PRESS && e.action != GLFW_REPEAT) ||
        blunchShortcutHelpHeld())
      return false;
    bool copy = e.key == GLFW_KEY_C, cut = e.key == GLFW_KEY_X;
    bool paste = e.key == GLFW_KEY_V, all = e.key == GLFW_KEY_A;
    if (!(copy || cut || paste || all)) return false;
    if (!module->showingChannelsView()) {
      if (copy) {
        copyClipboard();
        return true;
      }
      if (all) {
        selectAll();
        return true;
      }
      return false;
    }
    if (all) {
      selectAll();
      module->controlSelection.selectOnly(0);
      selectRow(15, true);
      if (state) {
        state->cursor = cursor;
        state->selection = selection;
      }
      return true;
    }
    int begin = clamp(std::min(cursor, selection), 0, int(text.size()));
    int end = clamp(std::max(cursor, selection), 0, int(text.size()));
    if (copy || cut) {
      if (begin == end) return true;
      glfwSetClipboardString(APP->window->win,
                             text.substr(begin, end - begin).c_str());
      if (copy) return true;
    }
    if (module->visibleLayer() != ComputerscareBlunch::DRAFT) return true;
    std::string replacement;
    if (paste) {
      const char* value = glfwGetClipboardString(APP->window->win);
      if (!value) return true;
      replacement = value;
      replacement.erase(
          std::remove(replacement.begin(), replacement.end(), '\r'),
          replacement.end());
    }
    auto first = getAllViewTextPositionForOffset(text, begin);
    auto last = getAllViewTextPositionForOffset(text, end);
    int pieces = getLineCount(replacement);
    int finalRow = std::max(last.line, first.line + pieces - 1);
    if (finalRow >= 16) return true;
    for (int row = first.line; row <= finalRow; ++row)
      if (!module->channelsEditorEditingEnabled(row)) return true;
    auto before = captureSnapshot();
    std::array<std::string, 16> rows;
    for (int row = 0; row < 16; ++row) rows[row] = getLineInfo(text, row).text;
    std::string prefix = rows[first.line].substr(0, first.column);
    std::string suffix = rows[last.line].substr(last.column);
    // All view keeps one row per channel: cutting never joins channels, and
    // pasted newlines address successive channels rather than inserting rows.
    for (int row = first.line; row <= last.line; ++row) rows[row].clear();
    for (int part = 0; part < pieces; ++part)
      rows[first.line + part] = getLineInfo(replacement, part).text;
    rows[first.line] = prefix + rows[first.line];
    int tail = first.line + pieces - 1;
    rows[tail] += suffix;
    text.clear();
    for (int row = 0; row < 16; ++row) {
      if (row) text += '\n';
      text += rows[row];
    }
    cursor = selection =
        getLineInfo(text, tail).begin + int(rows[tail].size() - suffix.size());
    handlingTrackedInput = true;
    onChange(ChangeEvent{});
    handlingTrackedInput = false;
    if (text != before.text) {
      pushUndoSnapshot(before);
      redoStack.clear();
    }
    for (int row = first.line; row <= finalRow; ++row)
      module->syncChannelsEditorEdit(row);
    selectRow(tail, false);
    lastSnapshot = captureSnapshot();
    return true;
  }
  void constrainSelection() {
    if (!module || !module->showingChannelsView() || readOnly) return;
    BlunchLineInfo line = getLineInfo(text, getCursorLine());
    selection = std::max(line.begin, std::min(selection, line.end));
  }
  void onChange(const ChangeEvent& e) override {
    BlunchStateLock stateGuard(module);
    if (!suppressChangeTracking && module &&
        (module->visibleLayer() != ComputerscareBlunch::DRAFT ||
         blunchShortcutHelpHeld()) &&
        state) {
      text = state->text;
      cursor = state->cursor;
      selection = state->selection;
      return;
    }
    if (!suppressChangeTracking) updatePolicy();
    if (!suppressChangeTracking && module && module->showingChannelsView() &&
        state == &module->channelsEditorState &&
        (readOnly || std::count(text.begin(), text.end(), '\n') !=
                         ComputerscareBlunch::MAX_POLY_CHANNELS - 1)) {
      // An All-view row is one formula, never a way to merge/delete channel
      // rows.
      text = state->text;
      cursor = state->cursor;
      selection = state->selection;
      return;
    }
    ComputerscareTextEditor::onChange(e);
    if (!suppressChangeTracking && module && module->showingChannelsView() &&
        state == &module->channelsEditorState) {
      module->channelsCursorChannel = blunchChannelForChannelsViewLine(
          getCursorLine(), ComputerscareBlunch::MAX_POLY_CHANNELS);
      module->syncChannelsEditorEdit(module->channelsCursorChannel);
    }
  }
  void onSelectText(const SelectTextEvent& e) override {
    BlunchStateLock stateGuard(module);
    if ((module && (blunchShortcutHelpHeld())) ||
        computerscare::blunch::isShortcutHelpCharacter(e.codepoint)) {
      e.consume(this);
      return;
    }
    if (module && module->visibleLayer() != ComputerscareBlunch::DRAFT) {
      int position = cursor;
      module->peekNow = false;
      module->setFormulaLayer(ComputerscareBlunch::DRAFT);
      state = &module->visibleEditorState();
      syncFromState();
      cursor = selection = std::min(position, int(text.size()));
    }
    updatePolicy();
    constrainSelection();
    ComputerscareTextEditor::onSelectText(e);
  }
  void onSelectKey(const SelectKeyEvent& e) override {
    BlunchStateLock stateGuard(module);
    if (e.key == GLFW_KEY_F8 && !(e.mods & RACK_MOD_MASK)) {
      if (e.action == GLFW_PRESS && settingsRequested) settingsRequested();
      e.consume(this);
      return;
    }
    if (clipboardKey(e)) {
      e.consume(this);
      return;
    }
    if (module && module->showingChannelsView() &&
        (e.action == GLFW_PRESS || e.action == GLFW_REPEAT)) {
      if ((e.mods & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER)) &&
          !(e.mods & GLFW_MOD_SHIFT) &&
          (e.key == GLFW_KEY_ENTER || e.key == GLFW_KEY_KP_ENTER ||
           e.key == GLFW_KEY_COMMA)) {
        module->syncChannelsEditorEdit(module->channelsCursorChannel);
        if (e.key == GLFW_KEY_COMMA)
          module->controlStopRequests.fetch_or(module->transportTargets());
        else
          module->playSelection();
        e.consume(this);
        return;
      }
    }
    // All view has fixed channel rows: Enter neither opens nor inserts rows.
    // Tab toggles views; Enter in All does not navigate.
    if (module && (e.key == GLFW_KEY_ENTER || e.key == GLFW_KEY_KP_ENTER) &&
        (e.mods & RACK_MOD_MASK) == 0 && module->showingChannelsView()) {
      e.consume(this);
      return;
    }

    if (module && module->handleLayerKey(e.key, e.mods, e.action)) {
      state = &module->visibleEditorState();
      syncFromState();
      updatePolicy();
      e.consume(this);
      return;
    }
    if ((module && blunchShortcutHelpHeld()) ||
        computerscare::blunch::isShortcutHelpKey(e.key, e.keyName, e.mods)) {
      e.consume(this);
      return;
    }

    updatePolicy();
    ComputerscareTextEditor::onSelectKey(e);
    if (module && module->showingChannelsView() &&
        (e.key == GLFW_KEY_UP || e.key == GLFW_KEY_DOWN ||
         e.key == GLFW_KEY_LEFT || e.key == GLFW_KEY_RIGHT ||
         e.key == GLFW_KEY_HOME || e.key == GLFW_KEY_END))
      selectRow(clamp(getCursorLine(), 0, 15), (e.mods & GLFW_MOD_SHIFT) != 0);

    updatePolicy();
  }
  Menu* openLineMenu(Vec position) {
    bool overview = module->showingChannelsView();
    int line = getAllViewTextPositionForOffset(
                   text, clamp(getTextPosition(position), 0, int(text.size())))
                   .line;
    int channel = clamp(overview ? line : module->focusedChannel, 0, 15);
    std::string lineText = getLineInfo(text, line).text;
    auto* blunch = module;
    auto* menu = createMenu();
    bool playing = blunch->channelPlaying(channel) &&
                   (overview || blunch->sequencers[channel].activeLine == line);
    std::string target = overview ? "channel " + std::to_string(channel + 1)
                                  : "line " + std::to_string(line + 1);
    std::string playLabel = "Play " + target;
    if (playing) {
      target[0] = overview ? 'C' : 'L';
      playLabel = target + " playing";
    }
    menu->addChild(createMenuItem(
        playLabel, "",
        [blunch, overview, channel, line]() {
          BlunchStateLock guard(blunch);
          if (overview) blunch->syncChannelsEditorEdit(channel);
          int previous = blunch->focusedChannel;
          blunch->focusedChannel = channel;
          // Match keyboard Play, but target the clicked row rather than the
          // current selection. Detail view starts at the clicked formula.
          if (blunch->params[ComputerscareBlunch::RUN_PARAM].getValue() <= .5f)
            for (int ch = 0; ch < 16; ++ch) blunch->stopSequencer(ch, true);
          blunch->playFromLine(overview ? blunch->channelOverviewLine(channel)
                                        : line);
          blunch->focusedChannel = previous;
          blunch->refreshChannelsEditorState();
        },
        playing));
    if (overview)
      menu->addChild(
          createMenuItem("Stop channel " + std::to_string(channel + 1), "",
                         [blunch, channel]() {
                           blunch->controlStopRequests.fetch_or(1u << channel);
                         }));
    bool draft = overview ? blunch->channelHasDraft(channel)
                          : blunch->lineHasDraft(channel, line);
    bool next = overview
                    ? blunch->channelHasNext(channel)
                    : blunch->pendingFormulas[channel].lines.count(line) != 0;
    if (draft || next) menu->addChild(new MenuSeparator);
    if (draft)
      menu->addChild(createMenuItem("Stage changes", "",
                                    [blunch, overview, channel, line]() {
                                      BlunchStateLock guard(blunch);
                                      if (overview)
                                        blunch->syncChannelsEditorEdit(channel);
                                      int previous = blunch->focusedChannel;
                                      blunch->focusedChannel = channel;
                                      if (overview)
                                        blunch->executePage();
                                      else
                                        blunch->executeLine(line, false, true);
                                      blunch->focusedChannel = previous;
                                      blunch->refreshChannelsEditorState(true);
                                      blunch->editorViewDirty = true;
                                    }));
    if (draft)
      menu->addChild(createMenuItem(
          "Revert changes", "", [blunch, overview, channel, line]() {
            BlunchStateLock guard(blunch);
            if (overview ? !blunch->channelHasDraft(channel)
                         : !blunch->lineHasDraft(channel, line))
              return;
            if (overview)
              blunch->discardChannelPending(channel);
            else {
              int previous = blunch->focusedChannel;
              blunch->focusedChannel = channel;
              blunch->cancelPendingLine(line);
              blunch->focusedChannel = previous;
              blunch->refreshChannelsEditorState(true);
              blunch->editorViewDirty = true;
            }
          }));
    if (next)
      menu->addChild(createMenuItem(
          "Unstage changes", "", [blunch, overview, channel, line]() {
            blunch->unstageChanges(channel, overview ? -1 : line);
          }));
    menu->addChild(new MenuSeparator);
    menu->addChild(createMenuItem("Copy line", "", [lineText]() {
      glfwSetClipboardString(APP->window->win, lineText.c_str());
    }));
    menu->addChild(new MenuSeparator);
    updatePolicy();
    bool selected = cursor != selection;
    auto clipboard = [this](int key) {
      // Use the same path as keyboard shortcuts, including All-view row
      // boundaries, read-only protection, and editor undo history.
      widget::EventContext context;
      SelectKeyEvent event;
      event.context = &context;
      event.key = key;
      event.mods = RACK_MOD_CTRL;
      event.action = GLFW_PRESS;
      onSelectKey(event);
    };
    menu->addChild(createMenuItem(
        "Cut", RACK_MOD_CTRL_NAME + std::string("+X"),
        [clipboard]() { clipboard(GLFW_KEY_X); }, !selected || readOnly));
    menu->addChild(createMenuItem(
        "Copy", RACK_MOD_CTRL_NAME + std::string("+C"),
        [clipboard]() { clipboard(GLFW_KEY_C); }, !selected));
    menu->addChild(createMenuItem(
        "Paste", RACK_MOD_CTRL_NAME + std::string("+V"),
        [clipboard]() { clipboard(GLFW_KEY_V); }, readOnly));
    return menu;
  }
  void onButton(const ButtonEvent& e) override {
    BlunchStateLock stateGuard(module);
    if (module && blunchShortcutHelpHeld()) {
      e.consume(this);
      return;
    }

    if (module && module->showingChannelsView() &&
        e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS &&
        (e.mods & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER))) {
      APP->event->setSelectedWidget(this);
      int row = rowAt(e.pos);
      module->controlSelection.focus = row;
      module->controlSelection.toggleFocused();
      module->focusControlRow();
      state = &module->channelsEditorState;
      syncFromState();
      e.consume(this);
      return;
    }
    if (module && module->showingChannelsView() &&
        e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
      selectingRows = true;
      selectRow(rowAt(e.pos), (e.mods & GLFW_MOD_SHIFT) != 0);
    }
    if (module && e.button == GLFW_MOUSE_BUTTON_RIGHT &&
        e.action == GLFW_PRESS) {
      openLineMenu(e.pos);
      e.consume(this);
      return;
    }
    int anchor = selection;
    ComputerscareTextEditor::onButton(e);
    if ((e.mods & GLFW_MOD_SHIFT) && e.button == GLFW_MOUSE_BUTTON_LEFT &&
        e.action == GLFW_PRESS) {
      selection = anchor;
      if (state) state->selection = selection;
    }
    updatePolicy();
  }
  void onDragEnd(const DragEndEvent& e) override {
    selectingRows = false;
    ComputerscareTextEditor::onDragEnd(e);
  }
  void onDoubleClick(const DoubleClickEvent& e) override {
    BlunchStateLock stateGuard(module);
    if (module && (blunchShortcutHelpHeld())) {
      e.consume(this);
      return;
    }
    ComputerscareTextEditor::onDoubleClick(e);
  }
  void onDragHover(const DragHoverEvent& e) override {
    BlunchStateLock stateGuard(module);
    if (module && module->showingChannelsView() && selectingRows &&
        e.origin == this) {
      selectRow(rowAt(e.pos), true);
    }
    if (module && (blunchShortcutHelpHeld())) {
      e.consume(this);
      return;
    }
    ComputerscareTextEditor::onDragHover(e);
  }
};

struct BlunchTitle : TransparentWidget {
  void draw(const DrawArgs& args) override {
    std::shared_ptr<Font> font = APP->window->loadFont(
        asset::plugin(pluginInstance, "res/fonts/Oswald-Regular.ttf"));
    if (!font || font->handle < 0) {
      return;
    }

    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, 15.f);
    nvgFillColor(args.vg, nvgRGB(0x18, 0x18, 0x18));
    nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_TOP);
    nvgText(args.vg, box.size.x - 8.f, 0.f, "Blunch", NULL);
  }
};

struct BlunchExternalClockLabels : TransparentWidget {
  void draw(const DrawArgs& args) override {
    std::shared_ptr<Font> font = APP->window->loadFont(
        asset::plugin(pluginInstance, "res/fonts/Oswald-Regular.ttf"));
    if (!font || font->handle < 0) {
      return;
    }

    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, 16.f);
    nvgFillColor(args.vg, nvgRGB(0x18, 0x18, 0x18));
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);

    const char* labels[] = {"w", "x", "y", "z"};
    const float jackCenters[] = {12.f, 42.f, 72.f, 102.f};
    for (int i = 0; i < 4; i++) {
      nvgText(args.vg, jackCenters[i], 2.f, labels[i], NULL);
    }
  }
};

struct BlunchSpeedOfTimeLabel : TransparentWidget {
  void draw(const DrawArgs& args) override {
    std::shared_ptr<Font> font = APP->window->loadFont(
        asset::plugin(pluginInstance, "res/fonts/Oswald-Regular.ttf"));
    if (!font || font->handle < 0) {
      return;
    }

    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, 8.f);
    nvgFillColor(args.vg, nvgRGB(0x18, 0x18, 0x18));
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
    nvgText(args.vg, box.size.x * 0.5f, 0.f, "time", NULL);
  }
};

struct BlunchSeedLabel : TransparentWidget {
  void draw(const DrawArgs& args) override {
    std::shared_ptr<Font> font = APP->window->loadFont(
        asset::plugin(pluginInstance, "res/fonts/Oswald-Regular.ttf"));
    if (!font || font->handle < 0) {
      return;
    }

    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, 8.f);
    nvgFillColor(args.vg, nvgRGB(0x18, 0x18, 0x18));
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
    nvgText(args.vg, box.size.x * 0.5f, 0.f, "seed", NULL);
  }
};

struct BlunchChannelChoiceItem : MenuItem {
  ComputerscareBlunch* module = nullptr;
  int channel = -1;
  void step() override {
    BlunchStateLock stateGuard(module);
    rightText = CHECKMARK(
        module && (channel < 0 ? module->showingChannelsView()
                               : !module->showingChannelsView() &&
                                     module->focusedChannel == channel));
    MenuItem::step();
  }
  void draw(const DrawArgs& args) override {
    BlunchStateLock stateGuard(module);
    nvgSave(args.vg);
    if (module && channel >= module->selectedOutputChannelCount())
      nvgGlobalAlpha(args.vg, .4f);
    MenuItem::draw(args);
    nvgRestore(args.vg);
  }
  void onAction(const event::Action&) override {
    BlunchStateLock stateGuard(module);
    if (!module) return;
    if (channel < 0) {
      if (!module->showingChannelsView()) module->switchEditorView();
    } else {
      module->channelsCursorChannel = channel;
      module->openFocusedChannelEditPage();
    }
  }
};
struct BlunchChannelLabel : phlooper::WarpedDropdown {
  ComputerscareBlunch* module = nullptr;
  WeakPtr<ui::MenuOverlay> activeMenu;
  std::array<std::unique_ptr<widget::SvgWidget>, 17> captions;
  // Keep complete paths explicit so packaged-asset validation checks every
  // caption.
  std::string captionPath(int channel) {
    switch (channel) {
      case 0:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-0.svg");
      case 1:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-1.svg");
      case 2:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-2.svg");
      case 3:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-3.svg");
      case 4:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-4.svg");
      case 5:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-5.svg");
      case 6:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-6.svg");
      case 7:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-7.svg");
      case 8:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-8.svg");
      case 9:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-9.svg");
      case 10:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-10.svg");
      case 11:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-11.svg");
      case 12:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-12.svg");
      case 13:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-13.svg");
      case 14:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-14.svg");
      case 15:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-15.svg");
      case 16:
        return asset::plugin(pluginInstance,
                             "res/components/blunch-channels/channel-16.svg");
    }
    return "";
  }
  std::string label() override { return ""; }
  bool isPressed() override {
    BlunchStateLock stateGuard(module);
    auto* overlay = activeMenu.get();
    return overlay && !overlay->requestedDelete;
  }
  std::string viewIndicator() const {
    if (!module || module->visibleLayer() == ComputerscareBlunch::DRAFT)
      return "";
    return ComputerscareBlunch::layerName(module->visibleLayer());
  }
  void draw(const DrawArgs& args) override {
    BlunchStateLock stateGuard(module);
    configure(54.f, 25.f, 2.5f, 1.5f, .7f, 105);
    faceColor = nvgRGB(215, 215, 215);
    textSize = 10;
    phlooper::WarpedDropdown::draw(args);
    int channel = module && module->showingChannelsView() ? 0
                  : module ? module->focusedChannel + 1
                           : 1;
    channel = clamp(channel, 0, 16);
    if (!captions[channel]) {
      captions[channel].reset(new widget::SvgWidget);
      captions[channel]->setSvg(APP->window->loadSvg(captionPath(channel)));
    }
    nvgSave(args.vg);
    nvgIntersectScissor(args.vg, 3, 3, 50, 19);
    std::string indicator = viewIndicator();
    float scale = indicator.empty() ? 1.f : .8f;
    nvgTranslate(
        args.vg, box.size.x - 7.f - captions[channel]->box.size.x * scale,
        indicator.empty() ? (box.size.y - captions[channel]->box.size.y) * .5f +
                                (isPressed() ? 1.f : -1.f)
                          : 2.f);
    nvgScale(args.vg, scale, scale);
    captions[channel]->draw(args);
    nvgRestore(args.vg);
    if (!indicator.empty()) {
      auto font =
          APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
      if (font) {
        nvgSave(args.vg);
        nvgBeginPath(args.vg);
        nvgRect(args.vg, 5, 15, 28, 9);
        nvgFillColor(args.vg, nvgRGB(20, 35, 32));
        nvgFill(args.vg);
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 8.f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, nvgRGB(255, 238, 154));
        nvgText(args.vg, 19, 19.5f, indicator.c_str(), nullptr);
        nvgRestore(args.vg);
      }
    }
  }
  void onButton(const event::Button& e) override {
    BlunchStateLock stateGuard(module);
    if (!module || e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS)
      return;
    auto* menu = createMenu();
    activeMenu = menu->getAncestorOfType<ui::MenuOverlay>();
    for (int channel = -1; channel < 16; ++channel) {
      auto* item = new BlunchChannelChoiceItem;
      item->module = module;
      item->channel = channel;
      item->text =
          channel < 0 ? "All" : "Channel " + std::to_string(channel + 1);
      menu->addChild(item);
    }
    e.consume(this);
  }
};

// Editing/settings selector.
#include "BlunchSettings.hpp"
static void appendBlunchSyncMenu(Menu* menu, ComputerscareBlunch* blunch) {
  computerscare::appendTerminalSettings(menu,
                                        blunchSettings(blunch)[1].children);
}

struct BlunchSyncDropdown : phlooper::WarpedDropdown {
  ComputerscareBlunch* blunch = nullptr;
  WeakPtr<ui::MenuOverlay> activeMenu;
  std::string label() override { return "Sync"; }
  bool isPressed() override { return activeMenu.get() != nullptr; }
  BlunchSyncDropdown() {
    configure(22.f, 11.f, 1.5f, 1.f, .7f, 113);
    textSize = 9.f;
    faceColor = nvgRGB(205, 205, 205);
  }
  void onButton(const event::Button& e) override {
    if (blunch && e.button == GLFW_MOUSE_BUTTON_LEFT &&
        e.action == GLFW_PRESS) {
      BlunchStateLock lock(blunch);
      auto* menu = createMenu();
      activeMenu = menu->getAncestorOfType<ui::MenuOverlay>();
      appendBlunchSyncMenu(menu, blunch);
      e.consume(this);
    }
  }
};

struct BlunchEditSettingsToggle : phlooper::WarpedDropdown {
  ComputerscareBlunch* blunch = nullptr;
  std::function<void()> changed;
  std::function<bool()> settingsOpen;
  widget::SvgWidget captions[2];
  BlunchEditSettingsToggle() {
    captions[0].setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/blunch-channels/edit.svg")));
    captions[1].setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/blunch-channels/settings.svg")));
  }
  std::string label() override { return ""; }
  bool isPressed() override { return settingsOpen && settingsOpen(); }
  void draw(const DrawArgs& args) override {
    configure(20.f, 11.f, 1.5f, 1.f, .7f, 106);
    faceColor = nvgRGB(205, 205, 205);
    phlooper::WarpedDropdown::draw(args);
    auto& caption = captions[isPressed() ? 1 : 0];
    nvgSave(args.vg);
    nvgTranslate(args.vg, (box.size.x - caption.box.size.x * .6f) * .5f - .5f,
                 (box.size.y - caption.box.size.y * .6f) * .5f +
                     (isPressed() ? .5f : -.5f));
    nvgScale(args.vg, .6f, .6f);
    caption.draw(args);
    nvgRestore(args.vg);
  }
  void onButton(const event::Button& e) override {
    if (blunch && e.button == GLFW_MOUSE_BUTTON_LEFT &&
        e.action == GLFW_PRESS) {
      if (changed) changed();
      e.consume(this);
    }
  }
};

struct BlunchChannelTransport : phlooper::WarpedDropdown {
  ComputerscareBlunch* blunch = nullptr;
  bool stop = false, cancel = false, pressed = false;
  std::function<void()> preparePlay;
  widget::SvgWidget icons[2];
  WeakPtr<ui::Tooltip> hoverTooltip;
  BlunchChannelTransport() {
    icons[0].setSvg(APP->window->loadSvg(
        asset::plugin(pluginInstance, "res/components/blunch-play.svg")));
    icons[1].setSvg(APP->window->loadSvg(
        asset::plugin(pluginInstance, "res/components/blunch-stop.svg")));
  }
  void destroyTooltip() {
    if (auto* tooltip = hoverTooltip.get()) tooltip->requestDelete();
    hoverTooltip = nullptr;
  }
  ~BlunchChannelTransport() override { destroyTooltip(); }
  std::string tooltipText() const {
    BlunchStateLock stateGuard(blunch);
    if (!blunch) return "";
    int ch = channel();
    unsigned targets = blunch->transportTargets();
    if (!cancel && (targets & (targets - 1)))
      return stop ? "Stop selected channels [Mod+,]"
                  : "Apply / start selected channels [Mod+Enter]";
    if (cancel) {
      if (blunch->channelHasDraft(ch))
        return string::f(
            "Discard Draft for channel %d (Shift: discard Next too)", ch + 1);
      return blunch->channelHasNext(ch)
                 ? string::f("Unstage Next for channel %d", ch + 1)
                 : string::f("Channel %d: no changes", ch + 1);
    }
    if (!stop && !blunch->showingChannelsView())
      return string::f("Apply / start channel %d, line %d [Mod+Enter]", ch + 1,
                       blunch->selectedLine + 1);
    if (!stop && blunch->channelHasPendingFormula(ch))
      return string::f("Apply / start channel %d [Mod+Enter]", ch + 1);
    return stop ? string::f("Stop channel %d", ch + 1)
                : string::f("Channel %d: %s", ch + 1,
                            blunch->channelPlaying(ch) ? "playing" : "stopped");
  }
  void onEnter(const EnterEvent& e) override {
    phlooper::WarpedDropdown::onEnter(e);
    if (!blunch || !settings::tooltips || hoverTooltip.get()) return;
    auto* tooltip = new ui::Tooltip;
    tooltip->text = tooltipText();
    APP->scene->addChild(tooltip);
    hoverTooltip = tooltip;
  }
  void step() override {
    BlunchStateLock stateGuard(blunch);
    phlooper::WarpedDropdown::step();
    if (auto* tooltip = hoverTooltip.get()) tooltip->text = tooltipText();
  }
  int channel() const {
    return blunch->showingChannelsView() ? blunch->channelsCursorChannel
                                         : blunch->focusedChannel;
  }
  bool pending() const {
    BlunchStateLock stateGuard(blunch);
    return blunch && blunch->channelHasPendingFormula(channel());
  }
  std::string label() override { return cancel ? "x" : ""; }
  bool isPressed() override {
    BlunchStateLock stateGuard(blunch);
    if (!stop && !cancel && pending()) return false;
    return pressed ||
           (!stop && !cancel && blunch && blunch->channelPlaying(channel()));
  }
  void draw(const DrawArgs& args) override {
    BlunchStateLock stateGuard(blunch);
    configure(cancel ? 11.f : 14.f, 13.f, 2.5f, 1.25f, .6f,
              cancel ? 112
              : stop ? 111
                     : 110);
    textSize = 11.f;
    faceColor = cancel ? nvgRGB(190, 190, 190) : COLOR_COMPUTERSCARE_GREEN;
    if (!stop && !cancel && pending())
      faceColor = nvgLerpRGBA(COLOR_COMPUTERSCARE_GREEN, nvgRGB(255, 238, 154),
                              blunchPendingPulse());
    phlooper::WarpedDropdown::draw(args);
    if (cancel) return;
    float shift = isPressed() ? upDepth + downDepth : 0.f;
    nvgSave(args.vg);
    nvgTranslate(args.vg, (stop ? 3.f : 2.5f) + shift, 2.f + shift * .65f);
    icons[stop ? 1 : 0].draw(args);
    nvgRestore(args.vg);
  }
  void onButton(const ButtonEvent& e) override {
    BlunchStateLock stateGuard(blunch);
    if (!blunch || e.button != GLFW_MOUSE_BUTTON_LEFT) return;
    if (e.action == GLFW_PRESS) {
      pressed = true;
      unsigned bit = blunch->transportTargets();
      if (cancel)
        blunch->discardChannelPending(channel(),
                                      (e.mods & GLFW_MOD_SHIFT) != 0);
      else if (stop)
        blunch->controlStopRequests.fetch_or(bit);
      else {
        if (preparePlay) preparePlay();
        blunch->playSelection();
      }
    } else if (e.action == GLFW_RELEASE)
      pressed = false;
    e.consume(this);
  }
  void onDragEnd(const DragEndEvent&) override { pressed = false; }
  void onLeave(const LeaveEvent& e) override {
    pressed = false;
    destroyTooltip();
    phlooper::WarpedDropdown::onLeave(e);
  }
};

struct BlunchSquareFace : phlooper::WarpedDropdown {
  std::string caption;
  bool down = false;
  std::string label() override { return caption; }
  bool isPressed() override { return down; }
};
struct BlunchManualReset : widget::OpaqueWidget {
  ComputerscareBlunch* module = nullptr;
  unsigned mask = 0;
  BlunchSquareFace face;
  WeakPtr<ui::Tooltip> hoverTooltip;
  void destroyHoverTooltip() {
    if (auto* tooltip = hoverTooltip.get()) tooltip->requestDelete();
    hoverTooltip = nullptr;
  }
  ~BlunchManualReset() override { destroyHoverTooltip(); }
  void onEnter(const event::Enter& e) override {
    widget::OpaqueWidget::onEnter(e);
    if (!settings::tooltips || hoverTooltip.get()) return;
    auto* tooltip = new ui::Tooltip;
    tooltip->text = "Reset " + face.caption;
    APP->scene->addChild(tooltip);
    hoverTooltip = tooltip;
  }
  void draw(const DrawArgs& args) override {
    BlunchStateLock stateGuard(module);
    face.draw(args);
  }
  void onButton(const event::Button& e) override {
    BlunchStateLock stateGuard(module);
    if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
      face.down = true;
      if (module)
        module->manualResets.fetch_or(mask, std::memory_order_relaxed);
      e.consume(this);
    }
  }
  void onDragEnd(const event::DragEnd&) override { face.down = false; }
  void onLeave(const event::Leave& e) override {
    widget::OpaqueWidget::onLeave(e);
    face.down = false;
    destroyHoverTooltip();
  }
};
struct BlunchAdvanceModeButton : ComputerscareBlankButton {
  static constexpr float DRAW_SCALE_X = 0.72f;
  std::string label = "Line";

  BlunchAdvanceModeButton() {
    momentary = false;
    box.size.x *= DRAW_SCALE_X;
  }

  void draw(const DrawArgs& args) override {
    BlunchSquareFace face;
    face.configure(box.size.x, box.size.y, 3.f, 2.f, .7f, 71);
    face.caption = label;
    face.down = getParamQuantity() && getParamQuantity()->getValue() > .5f;
    face.faceColor = nvgRGB(36, 201, 166);
    face.textSize = 10.f;
    face.draw(args);
  }
};

struct BlunchModeMenuItem : MenuItem {
  ComputerscareBlunch* module = nullptr;
  int paramId = 0;
  int mode = 0;

  void onAction(const event::Action& e) override {
    if (module) {
      module->params[paramId].setValue(mode);
    }
  }

  void step() override {
    if (module) {
      int currentMode = std::max(
          0, std::min((int)std::round(module->params[paramId].getValue()),
                      paramId == ComputerscareBlunch::WAIT_MODE_PARAM
                          ? BLUNCH_WAIT_MODE_COUNT - 1
                          : BLUNCH_ADVANCE_MODE_COUNT - 1));
      rightText = CHECKMARK(currentMode == mode);
    }
    MenuItem::step();
  }
};

struct BlunchRunInputModeMenuItem : MenuItem {
  ComputerscareBlunch* blunch = nullptr;
  int mode = 0;

  void onAction(const event::Action& e) override {
    if (blunch) {
      blunch->runInputMode = mode;
    }
  }

  void step() override {
    rightText = CHECKMARK(blunch && blunch->runInputMode == mode);
    MenuItem::step();
  }
};

struct BlunchModeMenuButton : ComputerscareBlankButton {
  static constexpr float DRAW_SCALE_X = 0.72f;
  ComputerscareBlunch* blunch = nullptr;
  WeakPtr<ui::MenuOverlay> activeMenuOverlay;
  ui::Tooltip* hoverTooltip = NULL;
  int paramId = ComputerscareBlunch::WAIT_MODE_PARAM;
  std::string label = "Wait";
  std::string menuLabel = "Wait";
  int menuFrame = -1;

  BlunchModeMenuButton() {
    momentary = true;
    box.size.x *= DRAW_SCALE_X;
  }

  ~BlunchModeMenuButton() { destroyHoverTooltip(); }

  int modeCount() const {
    return paramId == ComputerscareBlunch::WAIT_MODE_PARAM
               ? BLUNCH_WAIT_MODE_COUNT
               : BLUNCH_ADVANCE_MODE_COUNT;
  }

  int currentMode() const {
    if (!blunch) {
      return paramId == ComputerscareBlunch::WAIT_MODE_PARAM ? 0 : 1;
    }
    return std::max(
        0, std::min((int)std::round(blunch->params[paramId].getValue()),
                    modeCount() - 1));
  }

  const std::string& modeName(int mode) const {
    if (paramId == ComputerscareBlunch::WAIT_MODE_PARAM) {
      return BLUNCH_WAIT_MODE_NAMES[mode];
    }
    return BLUNCH_ADVANCE_MODE_NAMES[mode];
  }

  const std::string& modeDescription(int mode) const {
    if (paramId == ComputerscareBlunch::WAIT_MODE_PARAM) {
      return BLUNCH_WAIT_MODE_DESCRIPTIONS[mode];
    }
    if (paramId == ComputerscareBlunch::AUTO_BLOCK_ADVANCE_PARAM) {
      return BLUNCH_BLOCK_ADVANCE_MODE_DESCRIPTIONS[mode];
    }
    return BLUNCH_LINE_ADVANCE_MODE_DESCRIPTIONS[mode];
  }

  void createHoverTooltip() {
    if (!settings::tooltips || hoverTooltip) {
      return;
    }

    hoverTooltip = new ui::Tooltip;
    APP->scene->addChild(hoverTooltip);
  }

  void updateHoverTooltip() {
    if (!hoverTooltip) {
      return;
    }

    int mode = currentMode();
    hoverTooltip->text =
        menuLabel + ":\n" + modeName(mode) + "\n" + modeDescription(mode);
  }

  void destroyHoverTooltip() {
    if (!hoverTooltip) {
      return;
    }

    APP->scene->removeChild(hoverTooltip);
    delete hoverTooltip;
    hoverTooltip = NULL;
  }

  bool isMenuOpen() {
    ui::MenuOverlay* overlay = activeMenuOverlay.get();
    return overlay && !overlay->requestedDelete;
  }

  void updateMenuFrame() {
    int frame = isMenuOpen() ? 1 : 0;
    if (menuFrame == frame || frame >= (int)frames.size()) {
      return;
    }

    sw->setSvg(frames[frame]);
    fb->setDirty();
    menuFrame = frame;
    setIconPressed(frame == 1);
  }

  void step() override {
    ComputerscareBlankButton::step();
    updateMenuFrame();
    updateHoverTooltip();
  }

  void draw(const DrawArgs& args) override {
    updateMenuFrame();
    BlunchSquareFace face;
    face.configure(box.size.x, box.size.y, 3.f, 2.f, .7f, 72);
    face.caption = label;
    face.down = isMenuOpen();
    face.faceColor = nvgRGB(36, 201, 166);
    face.textSize = 10.f;
    face.draw(args);
  }

  void onDragEnd(const event::DragEnd& e) override {
    if (e.button == GLFW_MOUSE_BUTTON_LEFT && isMenuOpen()) {
      updateMenuFrame();
      return;
    }

    ComputerscareBlankButton::onDragEnd(e);
  }

  void onEnter(const event::Enter& e) override {
    createHoverTooltip();
    updateHoverTooltip();
    ComputerscareBlankButton::onEnter(e);
  }

  void onLeave(const event::Leave& e) override {
    destroyHoverTooltip();
    ComputerscareBlankButton::onLeave(e);
  }

  void onButton(const event::Button& e) override {
    if (e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS) {
      ComputerscareBlankButton::onButton(e);
      return;
    }

    e.consume(this);
    destroyHoverTooltip();
    if (!blunch) {
      return;
    }

    Menu* menu = createMenu();
    activeMenuOverlay = menu->getAncestorOfType<ui::MenuOverlay>();
    menu->addChild(createMenuLabel(menuLabel));
    if (paramId != ComputerscareBlunch::WAIT_MODE_PARAM) {
      const int menuOrder[BLUNCH_ADVANCE_MODE_COUNT] = {1, 2, 3, 4, 5, 0};
      for (int i = 0; i < BLUNCH_ADVANCE_MODE_COUNT; i++) {
        int mode = menuOrder[i];
        BlunchModeMenuItem* item = new BlunchModeMenuItem();
        item->text = BLUNCH_ADVANCE_MODE_NAMES[mode];
        item->module = blunch;
        item->paramId = paramId;
        item->mode = mode;
        menu->addChild(item);
      }
      updateMenuFrame();
      return;
    }
    for (int i = 0; i < BLUNCH_WAIT_MODE_COUNT; i++) {
      BlunchModeMenuItem* item = new BlunchModeMenuItem();
      item->text = BLUNCH_WAIT_MODE_NAMES[i];
      item->module = blunch;
      item->paramId = paramId;
      item->mode = i;
      menu->addChild(item);
    }
    updateMenuFrame();
  }
};

struct BlunchPanel : Widget {
  void draw(const DrawArgs& args) override {
    nvgBeginPath(args.vg);
    nvgRect(args.vg, 0, 0, box.size.x, box.size.y);
    nvgFillColor(args.vg, nvgRGB(222, 222, 222));
    nvgFill(args.vg);
    phlooper::WarpedBlock block;
    for (int i = 0; i < 3; ++i) {
      block.configure(
          Rect(Vec(i == 1 ? 1.f : 4.f, i == 0   ? 3
                                       : i == 1 ? 279
                                                : 335),
               Vec(i == 0 ? 135.f : box.size.x - (i == 1 ? 5.f : 8.f),
                   i == 0   ? 25
                   : i == 1 ? 54
                            : 43)),
          i == 2 ? 4.f : 3.f, i == 2 ? 2.8f : 1.8f, 81 + i,
          nvgRGB(i == 1   ? 232
                 : i == 2 ? 175
                          : 205,
                 i == 1   ? 232
                 : i == 2 ? 175
                          : 205,
                 i == 1   ? 232
                 : i == 2 ? 175
                          : 205));
      nvgSave(args.vg);
      nvgTranslate(args.vg, block.box.pos.x, block.box.pos.y);
      if (i == 0) block.cornerOffsets[1] = Vec(.4f, -2.f);
      if (i == 1) {
        // Mirroring turns this corner into the input frame's upper right.
        block.cornerOffsets[0] = Vec(-.6f, -1.8f);
        nvgTranslate(args.vg, block.box.size.x, 0.f);
        nvgScale(args.vg, -1.f, 1.f);
      }
      block.draw(args);
      nvgRestore(args.vg);
    }
  }
};

// A rack-level light-layer overlay stays above cables without taking mouse
// focus.
struct BlunchShortcutOverlay : widget::TransparentWidget {
  std::weak_ptr<std::function<void(const DrawArgs&)>> drawPopup;
  void step() override {
    if (drawPopup.expired()) requestDelete();
    widget::TransparentWidget::step();
  }
  void drawLayer(const DrawArgs& args, int layer) override {
    if (layer == 3)
      if (auto draw = drawPopup.lock()) (*draw)(args);
  }
};
struct BlunchLineHeightSlider : MenuParamSlider {
  ComputerscareBlunch* blunch;
  BlunchLineHeightSlider(ComputerscareBlunch* owner)
      : MenuParamSlider(owner->paramQuantities
                            [ComputerscareBlunch::EDITOR_LINE_HEIGHT_PARAM]),
        blunch(owner) {}
  void draw(const DrawArgs& args) override {
    BlunchStateLock stateGuard(blunch);
    nvgSave(args.vg);
    if (blunch->editorFitLines) nvgGlobalAlpha(args.vg, .35f);
    MenuParamSlider::draw(args);
    nvgRestore(args.vg);
  }
  void onDragStart(const DragStartEvent& e) override {
    if (!blunch->editorFitLines)
      MenuParamSlider::onDragStart(e);
    else
      e.consume(this);
  }
  void onDragMove(const DragMoveEvent& e) override {
    if (!blunch->editorFitLines) MenuParamSlider::onDragMove(e);
  }
  void onDoubleClick(const DoubleClickEvent& e) override {
    BlunchStateLock stateGuard(blunch);
    if (!blunch->editorFitLines)
      MenuParamSlider::onDoubleClick(e);
    else
      e.consume(this);
  }
};

struct ComputerscareBlunchWidget : ModuleWidget {
  computerscare::VisualPanelMode visualMode;
  computerscare::VisualPanelBackdrop* compactBackdrop = nullptr;
  computerscare::ReturnToNormalButton* normalButton = nullptr;
  void draw(const DrawArgs& args) override {
    ModuleWidget::draw(args);
    visualMode.drawLabels(args);
  }
  void updateVisualMode() {
    auto* m = dynamic_cast<ComputerscareBlunch*>(module);
    visualMode.set(
        this, m && m->compactUi,
        {compactBackdrop, normalButton, editor, settings, editSettingsToggle,
         syncDropdown, channelLabel, channelPlay, channelStop, channelCancel});
    if (visualMode.active) {
      compactBackdrop->box.size = box.size;
      editor->box = Rect(Vec(7, 30), Vec(visualMode.normalWidth - 10, 343));
      normalButton->box.pos = Vec(6, 5);
    }
  }
  std::shared_ptr<std::function<void(const DrawArgs&)>> shortcutDraw;
  void drawShortcutPopup(const DrawArgs& args) {
    BlunchStateLock stateGuard(dynamic_cast<ComputerscareBlunch*>(module));
    if ((settings && settings->opened) || args.fb || !module ||
        !blunchShortcutHelpHeld())
      return;
    auto belongs = [this](widget::Widget* widget) {
      for (auto* current = widget; current; current = current->parent)
        if (current == this) return true;
      return false;
    };
    if (!belongs(APP->event->getHoveredWidget()) &&
        !belongs(APP->event->getSelectedWidget()) &&
        !belongs(APP->event->getDraggedWidget()) &&
        !APP->scene->rack->isSelected(this))
      return;
    auto font =
        APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
    if (!font) return;
    const char* editKeys[] = {"[Ctrl/Cmd+Enter]",  "[Esc]",
                              "[Tab / Shift+Tab]", "[Ctrl+[ / Ctrl+]]",
                              "[Ctrl+,]",          "[Ctrl+/]",
                              "[Ctrl+.]",          "[Ctrl+Space]"};
    const char* editActions[] = {"Apply / start selection",
                                 "Cancel / back to All",
                                 "All / channel view",
                                 "Previous / next ch",
                                 "Stop selection",
                                 "Toggle Run",
                                 "Stop all",
                                 "Start all"};
    const char** keys = editKeys;
    const char** actions = editActions;
    const int count = 11;
    float width = std::min(288.f, box.size.x - 12.f);
    float x = (box.size.x - width) * .5f, y = 43.f;
    nvgSave(args.vg);
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, x, y, width, 16.f + count * 14.f, 5.f);
    nvgFillColor(args.vg, nvgRGBA(16, 27, 25, 245));
    nvgFill(args.vg);
    nvgFontFaceId(args.vg, font->handle);
    nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFontSize(args.vg, 10.f);
    for (int i = 0; i < count; ++i) {
      float row = y + 15.f + i * 14.f;
      nvgFillColor(args.vg, nvgRGB(95, 220, 181));
      const char* extraKeys[] = {"[Ctrl+Shift+Enter]", "[F7]", "[F8]"};
      const char* extraActions[] = {"Stage page", "Draft / Next / Now",
                                    "Settings"};
      nvgText(args.vg, x + 9.f, row, i < 8 ? keys[i] : extraKeys[i - 8],
              nullptr);
      nvgFillColor(args.vg, nvgRGB(235, 240, 235));
      nvgText(args.vg, x + 116.f, row, i < 8 ? actions[i] : extraActions[i - 8],
              nullptr);
    }
    nvgRestore(args.vg);
  }
  BlunchPanel* panel = nullptr;
  ComputerscareSVGPanel* artwork = nullptr;
  BlunchTitle* title = nullptr;
  BlunchSpeedOfTimeLabel* speedOfTimeLabel = nullptr;
  BlunchSeedLabel* seedLabel = nullptr;
  BlunchChannelLabel* channelLabel = nullptr;
  BlunchEditSettingsToggle* editSettingsToggle = nullptr;
  BlunchSyncDropdown* syncDropdown = nullptr;
  BlunchChannelTransport* channelPlay = nullptr;
  BlunchChannelTransport* channelStop = nullptr;
  BlunchChannelTransport* channelCancel = nullptr;
  PolyOutputChannelsWidget* polyChannelsWidget = nullptr;
  BlunchExternalClockLabels* externalClockLabels = nullptr;
  ComputerscareTextEditor* editor = nullptr;
  computerscare::TerminalSettings* settings = nullptr;
  bool settingsFocusPending = false;
  void toggleSettings() {
    auto* blunch = dynamic_cast<ComputerscareBlunch*>(module);
    if (!blunch || !settings) return;
    if (settings->opened)
      settings->leave();
    else {
      settings->open(blunchSettings(blunch));
      // Rack finishes assigning mouse focus after the button handler returns.
      settingsFocusPending = true;
    }
  }
  PortWidget* externalClockWInput = nullptr;
  PortWidget* externalClockXInput = nullptr;
  PortWidget* externalClockYInput = nullptr;
  PortWidget* externalClockZInput = nullptr;
  PortWidget* resetBlockInput = nullptr;
  PortWidget* resetLineInput = nullptr;
  PortWidget* resetSequenceInput = nullptr;
  PortWidget* runInput = nullptr;
  PortWidget* clockOutput = nullptr;
  PortWidget* phaseOutput = nullptr;
  PortWidget* eoc1Output = nullptr;
  PortWidget* eoc2Output = nullptr;
  PortWidget* eoc3Output = nullptr;
  ComputerscareResizeHandle* leftHandle = nullptr;
  ComputerscareResizeHandle* rightHandle = nullptr;
  ComputerscareTextEditorState browserEditorState;
  int lastCursorLine = -1;
  int lastChannelsIndicatorChannel = -1;
  int channelsIndicatorChannel = 0;
  double channelsIndicatorStartTime = -10.0;
  bool wasShowingChannelsView = false;
  int lastChannelsEditorCursor = -1;
  std::string lastChannelsEditorText;

  ComputerscareBlunchWidget(ComputerscareBlunch* module) {
    setModule(module);
    visualMode.labelFor = [](app::PortWidget* p) {
      const char* inputs[] = {"W",           "X",          "Y",
                              "Z",           "Advance",    "Advance line",
                              "Reset block", "Reset line", "Reset page",
                              "Run",         "Time CV",    "Seed CV",
                              "Gate length"};
      const char* outputs[] = {"Clock", "EOB", "EOL", "EOP", "Phase"};
      return std::string(p->type == engine::Port::INPUT ? inputs[p->portId]
                                                        : outputs[p->portId]);
    };

    box.size =
        Vec(module ? module->width : ComputerscareBlunch::MIN_WIDTH, 380.f);

    compactBackdrop = new computerscare::VisualPanelBackdrop;
    compactBackdrop->visible = false;
    addChild(compactBackdrop);
    panel = new BlunchPanel();
    panel->box.size = box.size;
    addChild(panel);

    leftHandle = new ComputerscareResizeHandle();
    leftHandle->minWidth = ComputerscareBlunch::MIN_WIDTH;
    addChild(leftHandle);

    rightHandle = new ComputerscareResizeHandle();
    rightHandle->right = true;
    rightHandle->minWidth = ComputerscareBlunch::MIN_WIDTH;
    addChild(rightHandle);

    // Match Phlooper’s cached/oversampled rendering for small SVG lettering.
    artwork = new ComputerscareSVGPanel;
    artwork->setBackground(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/panels/ComputerscareBlunchPanel.svg")));
    addChild(artwork);
    title = new BlunchTitle();
    title->box.pos = Vec(0.f, 1.f);
    title->box.size = Vec(box.size.x, 18.f);
    title->visible = false;
    addChild(title);

    speedOfTimeLabel = new BlunchSpeedOfTimeLabel();
    speedOfTimeLabel->box.pos = Vec(4.f, 4.f);
    speedOfTimeLabel->box.size = Vec(28.f, 9.f);
    speedOfTimeLabel->visible = false;
    addChild(speedOfTimeLabel);

    seedLabel = new BlunchSeedLabel();
    seedLabel->box.pos = Vec(101.f, 4.f);
    seedLabel->box.size = Vec(24.f, 9.f);
    seedLabel->visible = false;
    addChild(seedLabel);

    editSettingsToggle = new BlunchEditSettingsToggle;
    editSettingsToggle->blunch = module;
    editSettingsToggle->box =
        Rect(Vec(box.size.x - 102.f, 3.f), Vec(20.f, 11.f));
    syncDropdown = new BlunchSyncDropdown;
    syncDropdown->blunch = module;
    syncDropdown->box.pos = Vec(box.size.x - 80.f, 3.f);
    addChild(syncDropdown);
    addChild(editSettingsToggle);
    channelPlay = new BlunchChannelTransport;
    channelStop = new BlunchChannelTransport;
    channelCancel = new BlunchChannelTransport;
    channelPlay->blunch = channelStop->blunch = channelCancel->blunch = module;
    channelCancel->cancel = true;
    channelCancel->box.size = Vec(11.f, 13.f);
    channelStop->stop = true;
    channelPlay->box.size = channelStop->box.size = Vec(14.f, 13.f);
    addChild(channelPlay);
    addChild(channelStop);
    addChild(channelCancel);
    channelLabel = new BlunchChannelLabel();
    channelLabel->module = module;
    channelLabel->box.pos = Vec(box.size.x - 57.f, 3.f);
    channelLabel->box.size = Vec(54.f, 25.f);
    addChild(channelLabel);

    addParam(createParam<SmallKnob>(Vec(46.f, 283.f), module,
                                    ComputerscareBlunch::SPEED_OF_TIME_PARAM));
    addParam(createParam<SmallKnob>(Vec(76.f, 283.f), module,
                                    ComputerscareBlunch::SEED_PARAM));
    addInput(createInput<JackSmallPointingDown>(
        Vec(47.f, 312.f), module, ComputerscareBlunch::TIME_CV_INPUT));
    addInput(createInput<JackSmallPointingDown>(
        Vec(77.f, 312.f), module, ComputerscareBlunch::SEED_CV_INPUT));

    addParam(createParam<SmallKnob>(Vec(69.f, 344.f), module,
                                    ComputerscareBlunch::GATE_LENGTH_PARAM));
    addInput(createInput<JackSmallPointingDown>(
        Vec(90.f, 347.f), module, ComputerscareBlunch::GATE_LENGTH_CV_INPUT));

    externalClockLabels = new BlunchExternalClockLabels();
    externalClockLabels->box.pos = Vec(0.f, 282.f);
    externalClockLabels->box.size = Vec(box.size.x, 12.f);
    externalClockLabels->visible = false;
    addChild(externalClockLabels);

    auto* blunchEditor = createWidget<BlunchTextEditor>(Vec(7.f, 30.f));
    blunchEditor->module = module;
    editor = blunchEditor;
    channelPlay->preparePlay = [this]() {
      auto* m = static_cast<ComputerscareBlunch*>(this->module);
      if (!m) return;
      if (m->showingSequenceView())
        m->selectedLine = editor->getCursorLine();
      else
        m->syncChannelsEditorEdit(m->channelsCursorChannel);
    };
    editSettingsToggle->settingsOpen = [this]() {
      return settings && settings->opened;
    };
    editSettingsToggle->changed = [this]() { toggleSettings(); };
    blunchEditor->settingsRequested = [this]() { toggleSettings(); };
    editor->box.size = Vec(box.size.x - 10.f, 243.f);
    editor->placeholder = "type a sequence...";
    editor->style.cornerRadius = 0.f;
    editor->style.rowTopPadding = 0.f;
    editor->style.fullWidthRows = true;
    editor->style.backgroundColor = nvgRGB(0x05, 0x06, 0x08);
    editor->style.drawBorder = false;
    editor->style.textColor = nvgRGB(0xee, 0xee, 0xea);
    editor->style.selectionColor = nvgRGBA(0x24, 0xc9, 0xa6, 0x85);
    editor->style.placeholderColor = nvgRGBA(0xee, 0xee, 0xea, 0x66);
    editor->submitOnEnter = true;
    if (module) {
      editor->setState(&module->sequenceEditorState());
    } else {
      browserEditorState.text = "120bpm\n[300 400]ms";
      editor->setState(&browserEditorState);
    }
    addChild(editor);
    settings = new computerscare::TerminalSettings;
    settings->visible = false;
    settings->textStyle = &editor->style;
    settings->frame = [this](const Widget::DrawArgs& args) {
      phlooper::drawDisplayFrame(args.vg, settings->box.size, -1.f, -1.f, 1.f,
                                 6.5f);
    };
    settings->sourceText = [this]() { return editor->text; };
    settings->theme = [module]() -> const computerscare::text_editor::Theme& {
      BlunchStateLock lock(module);
      return computerscare::text_editor::editorTheme(
          module ? module->editorTheme : 0);
    };
    settings->closed = [this]() { APP->event->setSelectedWidget(editor); };
    addChild(settings);

    BlunchAdvanceModeButton* runButton = createParam<BlunchAdvanceModeButton>(
        Vec(5.5f, 283.f), module, ComputerscareBlunch::RUN_PARAM);
    runButton->box.size = Vec(32, 18);
    runButton->label = "Run";
    addParam(runButton);

    polyChannelsWidget = new PolyOutputChannelsWidget(
        Vec(198.f, 340.f), module, ComputerscareBlunch::POLY_CHANNELS_PARAM);
    addChild(polyChannelsWidget);

    externalClockWInput = createInput<JackSmallPointingUp>(
        Vec(8.f, 290.f), module, ComputerscareBlunch::EXTERNAL_CLOCK_W_INPUT);
    externalClockXInput = createInput<JackSmallPointingUp>(
        Vec(38.f, 290.f), module, ComputerscareBlunch::EXTERNAL_CLOCK_X_INPUT);
    externalClockYInput = createInput<JackSmallPointingUp>(
        Vec(68.f, 290.f), module, ComputerscareBlunch::EXTERNAL_CLOCK_Y_INPUT);
    externalClockZInput = createInput<JackSmallPointingUp>(
        Vec(98.f, 290.f), module, ComputerscareBlunch::EXTERNAL_CLOCK_Z_INPUT);
    addInput(externalClockWInput);
    addInput(externalClockXInput);
    addInput(externalClockYInput);
    addInput(externalClockZInput);

    resetBlockInput = createInput<JackLargePointingDown>(
        Vec(38.f, 335.f), module, ComputerscareBlunch::RESET_BLOCK_INPUT);
    resetLineInput = createInput<JackLargePointingDown>(
        Vec(68.f, 335.f), module, ComputerscareBlunch::RESET_LINE_INPUT);
    resetSequenceInput = createInput<JackLargePointingDown>(
        Vec(98.f, 335.f), module, ComputerscareBlunch::RESET_SEQUENCE_INPUT);
    runInput = createInput<JackLargePointingDown>(
        Vec(8.f, 335.f), module, ComputerscareBlunch::RUN_INPUT);
    addInput(runInput);
    addInput(resetBlockInput);
    addInput(resetLineInput);
    addInput(resetSequenceInput);

    clockOutput = createOutput<JackLargePointingUp>(
        Vec(8.f, 356.f), module, ComputerscareBlunch::CLOCK_OUTPUT);
    eoc1Output = createOutput<JackLargePointingUp>(
        Vec(38.f, 356.f), module, ComputerscareBlunch::EOC1_OUTPUT);
    eoc2Output = createOutput<JackLargePointingUp>(
        Vec(68.f, 356.f), module, ComputerscareBlunch::EOC2_OUTPUT);
    eoc3Output = createOutput<JackLargePointingUp>(
        Vec(98.f, 356.f), module, ComputerscareBlunch::EOC3_OUTPUT);
    phaseOutput = createOutput<JackLargePointingUp>(
        Vec(38, 335), module, ComputerscareBlunch::PHASE_OUTPUT);
    addOutput(phaseOutput);
    addOutput(clockOutput);
    addOutput(eoc1Output);
    addOutput(eoc2Output);
    addOutput(eoc3Output);
    for (int i = 0; i < 3; ++i) {
      auto* reset = new BlunchManualReset;
      reset->module = module;
      reset->mask = 1u << i;
      reset->box = Rect(Vec(103.5f + i * 30.f, 283), Vec(28, 18));
      reset->face.configure(28, 18, 3.f, 2.f, .7f, 91 + i);
      reset->face.caption = i == 0 ? "Block" : i == 1 ? "Line" : "Page";
      reset->face.textSize = 10;
      reset->face.faceColor = nvgRGB(36, 201, 166);
      addChild(reset);
    }
    normalButton = new computerscare::ReturnToNormalButton;
    normalButton->visible = false;
    normalButton->action = [module]() {
      if (module) module->compactUi = false;
    };
    addChild(normalButton);
    applyLayout();
  }

  void applyLayout() {
    box.size.x = std::max(box.size.x, ComputerscareBlunch::MIN_WIDTH);
    if (panel) {
      panel->box.size = box.size;
    }
    if (title) {
      title->box.pos = Vec(0.f, 1.f);
      title->box.size.x = box.size.x;
    }
    if (speedOfTimeLabel) {
      speedOfTimeLabel->box.pos = Vec(4.f, 4.f);
    }
    if (seedLabel) {
      seedLabel->box.pos = Vec(101.f, 4.f);
    }
    if (editSettingsToggle)
      editSettingsToggle->box.pos = Vec(box.size.x - 102.f, 3.f);
    if (syncDropdown) syncDropdown->box.pos = Vec(box.size.x - 80.f, 3.f);
    if (channelPlay) channelPlay->box.pos = Vec(box.size.x - 100.f, 15.f);
    if (channelStop) channelStop->box.pos = Vec(box.size.x - 85.f, 15.f);
    if (channelCancel) channelCancel->box.pos = Vec(box.size.x - 70.f, 15.f);
    if (channelLabel) {
      channelLabel->box.pos = Vec(box.size.x - 57.f, 3.f);
      channelLabel->box.size = Vec(54.f, 25.f);
    }
    if (externalClockLabels) {
      externalClockLabels->box.size.x = box.size.x;
    }
    if (editor) {
      editor->box.pos = Vec(7, 30);
      editor->box.size = Vec(box.size.x - 10.f, 243);
    }
    if (polyChannelsWidget) {
      polyChannelsWidget->box.pos = Vec(0.f, 0.f);
      if (polyChannelsWidget->channelCountDisplay) {
        polyChannelsWidget->channelCountDisplay->box.pos = Vec(198.f, 340.f);
      }
      if (polyChannelsWidget->channelsKnob) {
        polyChannelsWidget->channelsKnob->box.pos = Vec(205.f, 343.f);
      }
    }
    if (rightHandle) {
      rightHandle->box.pos.x = box.size.x - rightHandle->box.size.x;
    }

    const float resetInputY = 298.f;
    const float outputY = 338.f;
    PortWidget* externalInputs[] = {externalClockWInput, externalClockXInput,
                                    externalClockYInput, externalClockZInput};
    PortWidget* resetInputs[] = {resetBlockInput, resetLineInput,
                                 resetSequenceInput};
    PortWidget* outputs[] = {clockOutput, phaseOutput, eoc1Output, eoc2Output,
                             eoc3Output};
    const float jackXs[] = {8.f, 38.f, 108.f, 138.f, 168.f};
    for (int i = 0; i < 4; i++) {
      if (externalInputs[i]) {
        externalInputs[i]->box.pos =
            Vec(196.f + (i % 2) * 18.f, 284.f + (i / 2) * 18.f);
      }
    }
    for (int i = 0; i < 5; ++i) outputs[i]->box.pos = Vec(jackXs[i], outputY);
    for (int i = 0; i < 3; i++) {
      if (resetInputs[i]) {
        resetInputs[i]->box.pos = Vec(
            117.5f + i * 30.f - resetInputs[i]->box.size.x * .5f, resetInputY);
      }
    }
    if (runInput) {
      runInput->box.pos = Vec(21.5f - runInput->box.size.x * .5f, resetInputY);
    }
  }

  void step() override {
    if (settingsFocusPending) {
      settingsFocusPending = false;
      if (settings && settings->opened) APP->event->setSelectedWidget(settings);
    }
    BlunchStateLock stateGuard(dynamic_cast<ComputerscareBlunch*>(module));
    if (module && parent && !shortcutDraw) {
      shortcutDraw = std::make_shared<std::function<void(const DrawArgs&)>>(
          [this](const DrawArgs& args) {
            nvgSave(args.vg);
            Vec offset = getRelativeOffset(Vec(), APP->scene->rack);
            nvgTranslate(args.vg, offset.x, offset.y);
            drawShortcutPopup(args);
            nvgRestore(args.vg);
          });
      auto* overlay = new BlunchShortcutOverlay;
      overlay->drawPopup = shortcutDraw;
      APP->scene->rack->addChild(overlay);
    }
    ModuleWidget::step();

    box.size.x = std::max(box.size.x, ComputerscareBlunch::MIN_WIDTH);

    ComputerscareBlunch* blunch = dynamic_cast<ComputerscareBlunch*>(module);
    if (blunch) {
      if (!visualMode.active && std::fabs(blunch->width - box.size.x) > 0.01f) {
        blunch->width = box.size.x;
      }
    }
    updateVisualMode();
    if (!visualMode.active) applyLayout();
    if (editor) {
      if (settings) {
        settings->box = editor->box;
        settings->visible = settings->opened;
        editor->visible = !settings->opened;
      }
      ComputerscareTextEditorState* state = nullptr;
      bool blinkHigh = false;
      float activeProgress = 0.f;

      if (blunch) {
        bool editorHasChannelsState =
            editor->state == &blunch->channelsEditorState;
        bool channelsCursorMovedInSameText =
            blunch->showingChannelsView() && editorHasChannelsState &&
            lastChannelsEditorCursor >= 0 &&
            editor->cursor != lastChannelsEditorCursor &&
            editor->text == lastChannelsEditorText;

        editor->style.fontSize =
            blunch->params[ComputerscareBlunch::EDITOR_FONT_SIZE_PARAM]
                .getValue();
        editor->style.fontWidthOffset =
            blunch->params[ComputerscareBlunch::EDITOR_FONT_WIDTH_PARAM]
                .getValue();
        editor->style.fontHeightOffset =
            blunch->params[ComputerscareBlunch::EDITOR_FONT_HEIGHT_PARAM]
                .getValue() +
            BLUNCH_FONT_HEIGHT_BASE;
        editor->style.letterSpacing =
            blunch->params[ComputerscareBlunch::EDITOR_LETTER_SPACING_PARAM]
                .getValue();
        editor->style.lineHeight =
            blunch->editorFitLines ? editor->box.size.y / 16.f : 0.f;
        editor->style.lineHeightScale =
            blunch->editorFitLines
                ? 1.f
                : 1.f + blunch
                            ->params
                                [ComputerscareBlunch::EDITOR_LINE_HEIGHT_PARAM]
                            .getValue();
        editor->style.lineWrapping =
            blunch->showingSequenceView() && blunch->editorLineWrapping;
        editor->openOnEnter = false;
        editor->stopShortcutEnabled = true;
        editor->readOnly =
            blunch->visibleLayer() != ComputerscareBlunch::DRAFT ||

            (blunch->showingChannelsView() &&
             !blunch->channelsEditorEditingEnabled(editor->getCursorLine()));
        editor->hideCursor = editor->readOnly;
        if (editor->commands.switchViewCount() != blunch->lastSwitchViewCount) {
          blunch->lastSwitchViewCount = editor->commands.switchViewCount();
          if (blunch->showingChannelsView() &&
              editor->state == &blunch->channelsEditorState) {
            blunch->channelsCursorChannel = blunchChannelForChannelsViewLine(
                editor->getCursorLine(),
                ComputerscareBlunch::MAX_POLY_CHANNELS);
            blunch->syncChannelsEditorEdit(blunch->channelsCursorChannel);
          }
          blunch->switchEditorView();
        }
        if (editor->commands.navigateChannelCount() !=
            blunch->lastNavigateChannelCount) {
          int forwardDelta = editor->commands.navigateChannelForwardCount -
                             blunch->lastNavigateChannelForwardCount;
          int backwardDelta = editor->commands.navigateChannelBackwardCount -
                              blunch->lastNavigateChannelBackwardCount;
          blunch->lastNavigateChannelCount =
              editor->commands.navigateChannelCount();
          blunch->lastNavigateChannelForwardCount =
              editor->commands.navigateChannelForwardCount;
          blunch->lastNavigateChannelBackwardCount =
              editor->commands.navigateChannelBackwardCount;
          if (blunch->showingSequenceView()) {
            int direction = forwardDelta > backwardDelta ? 1 : -1;
            blunch->navigateFocusedChannel(direction);
          }
        }
        if (editor->commands.openCount != blunch->lastOpenCount) {
          blunch->lastOpenCount = editor->commands.openCount;
          if (blunch->showingChannelsView()) {
            blunch->channelsCursorChannel = blunchChannelForChannelsViewLine(
                editor->getCursorLine(),
                ComputerscareBlunch::MAX_POLY_CHANNELS);
            if (editor->state == &blunch->channelsEditorState) {
              blunch->syncChannelsEditorEdit(blunch->channelsCursorChannel);
            }
            blunch->openFocusedChannelEditPage();
          }
        }
        if (editor->commands.startAllCount != blunch->lastStartAllCount) {
          blunch->lastStartAllCount = editor->commands.startAllCount;
          blunch->startAllRequested = true;
        }
        if (editor->commands.runToggleCount != blunch->lastRunToggleCount) {
          blunch->lastRunToggleCount = editor->commands.runToggleCount;
          blunch->toggleRunParam();
        }
        if (editor->commands.hardStopCount != blunch->lastHardStopCount) {
          blunch->lastHardStopCount = editor->commands.hardStopCount;
          blunch->params[ComputerscareBlunch::RUN_PARAM].setValue(0.f);
        }
        if (editor->commands.stopCount != blunch->lastStopCount) {
          blunch->lastStopCount = editor->commands.stopCount;
          if (blunch->showingChannelsView()) {
            blunch->channelsCursorChannel = blunchChannelForChannelsViewLine(
                editor->getCursorLine(),
                ComputerscareBlunch::MAX_POLY_CHANNELS);
            if (editor->state == &blunch->channelsEditorState) {
              blunch->syncChannelsEditorEdit(blunch->channelsCursorChannel);
            }
            blunch->stopSequencer(blunch->channelsCursorChannel, true);
            blunch->refreshChannelsEditorState();
          } else {
            blunch->stopSequencer(blunch->focusedChannel, true);
          }
        }
        if (editor->commands.submitCount != blunch->lastSubmitCount &&
            blunch->showingChannelsView()) {
          blunch->lastSubmitCount = editor->commands.submitCount;
          if (editor->state == &blunch->channelsEditorState) {
            blunch->channelsCursorChannel = blunchChannelForChannelsViewLine(
                editor->getCursorLine(),
                ComputerscareBlunch::MAX_POLY_CHANNELS);
            blunch->syncChannelsEditorEdit(blunch->channelsCursorChannel);
          }
          int previousFocusedChannel = blunch->focusedChannel;
          blunch->focusedChannel = blunch->channelsCursorChannel;
          if (blunch->playFromLine(
                  blunch->channelOverviewLine(blunch->focusedChannel)))
            blunch->refreshChannelsEditorState();
          blunch->focusedChannel = previousFocusedChannel;
        }
        if (blunch->showingChannelsView() &&
            editor->commands.cancelCount != blunch->lastCancelCount) {
          blunch->lastCancelCount = editor->commands.cancelCount;
          blunch->discardChannelPending(blunch->channelsCursorChannel);
        }
        if (blunch->showingChannelsView()) {
          if (blunch->forcedChannelsCursorChannel >= 0) {
            blunch->channelsCursorChannel = std::max(
                0, std::min(blunch->forcedChannelsCursorChannel,
                            ComputerscareBlunch::MAX_POLY_CHANNELS - 1));
            blunch->forcedChannelsCursorChannel = -1;
          } else if (editorHasChannelsState) {
            blunch->syncChannelsEditorEdit(blunch->channelsCursorChannel);
            if (channelsCursorMovedInSameText) {
              blunch->channelsCursorChannel = blunchChannelForChannelsViewLine(
                  editor->getCursorLine(),
                  ComputerscareBlunch::MAX_POLY_CHANNELS);
            }
            blunch->syncChannelsEditorEdit(blunch->channelsCursorChannel);
          }
          if (editorHasChannelsState) {
            blunch->channelsEditorState.cursor = editor->cursor;
            blunch->channelsEditorState.selection = editor->selection;
            for (int ch = 0; ch < ComputerscareBlunch::MAX_POLY_CHANNELS; ++ch)
              blunch->syncChannelsEditorEdit(ch);
          }
          blunch->refreshChannelsEditorState(true);
        }
        if (blunch->showingChannelsView()) {
          if (!wasShowingChannelsView ||
              blunch->channelsCursorChannel != lastChannelsIndicatorChannel) {
            channelsIndicatorChannel = blunch->channelsCursorChannel;
            channelsIndicatorStartTime = rack::system::getTime();
          }
          lastChannelsIndicatorChannel = blunch->channelsCursorChannel;
          wasShowingChannelsView = true;
        } else {
          wasShowingChannelsView = false;
          lastChannelsIndicatorChannel = -1;
        }
        state = &blunch->visibleEditorState();
        if (editor->state != state || blunch->editorViewDirty) {
          editor->state = state;
          editor->syncFromState();
          blunch->editorViewDirty = false;
          lastCursorLine = editor->getCursorLine();
        }
        if (blunch->pageSubmitCount != blunch->lastPageSubmitCount) {
          blunch->lastPageSubmitCount = blunch->pageSubmitCount;
          int previous = blunch->focusedChannel;
          if (blunch->showingChannelsView())
            blunch->focusedChannel = blunch->channelsCursorChannel;
          blunch->executePage();
          blunch->focusedChannel = previous;
        }
        if (blunch->showingSequenceView()) {
          if (blunch->selectedLineDirty) {
            editor->setCursorLine(blunch->selectedLine);
            blunch->selectedLineDirty = false;
          }
          if (blunch->randomizeCursorRestorePending) {
            editor->setCursorLineEdge(blunch->randomizeCursorRestoreLine,
                                      blunch->randomizeCursorRestoreAtEnd);
            blunch->randomizeCursorRestorePending = false;
          }
          blunch->selectedLine = editor->getCursorLine();
          bool focusChanged = blunch->selectedLine != lastCursorLine;
          lastCursorLine = blunch->selectedLine;
          if (blunch->visibleLayer() == ComputerscareBlunch::DRAFT)
            blunch->inspectFocusedLine(blunch->selectedLine, focusChanged);
          if (editor->commands.submitCount != blunch->lastSubmitCount) {
            blunch->lastSubmitCount = editor->commands.submitCount;
            blunch->playFromLine(blunch->selectedLine);
          }
          if (editor->commands.cancelCount != blunch->lastCancelCount) {
            blunch->lastCancelCount = editor->commands.cancelCount;
            if (blunch->lineHasDraft(blunch->focusedChannel,
                                     blunch->selectedLine) ||
                blunch->pendingFormulas[blunch->focusedChannel].lines.count(
                    blunch->selectedLine))
              blunch->cancelPendingLine(blunch->selectedLine);
            else
              blunch->returnToChannelsView();
            editor->state = &blunch->visibleEditorState();
            editor->syncFromState();
            lastCursorLine = editor->getCursorLine();
          }
        } else {
          blunch->lastCancelCount = editor->commands.cancelCount;
          blunch->lastOpenCount = editor->commands.openCount;
          blunch->lastStopCount = editor->commands.stopCount;
          blunch->lastRunToggleCount = editor->commands.runToggleCount;
          if (channelsCursorMovedInSameText) {
            blunch->channelsCursorChannel = blunchChannelForChannelsViewLine(
                editor->getCursorLine(),
                ComputerscareBlunch::MAX_POLY_CHANNELS);
          }
        }
        const BlunchSequencerRuntime& visibleSequencer =
            blunch->showingChannelsView()
                ? blunch->sequencerForChannel(blunch->channelsCursorChannel)
                : blunch->activeSequencer();
        int visibleChannel = blunch->showingChannelsView()
                                 ? blunch->channelsCursorChannel
                                 : blunch->focusedChannel;
        bool playing = blunch->channelPlaying(visibleChannel);
        blinkHigh = playing && visibleSequencer.activeClockOutputHigh;
        activeProgress = playing ? visibleSequencer.activeClockRamp : 0.f;
        editor->readOnly =
            blunch->visibleLayer() != ComputerscareBlunch::DRAFT ||

            (blunch->showingChannelsView() &&
             !blunch->channelsEditorEditingEnabled(editor->getCursorLine()));
        editor->hideCursor = editor->readOnly;
        if (blunch->showingChannelsView() &&
            editor->state == &blunch->channelsEditorState) {
          lastChannelsEditorCursor = editor->cursor;
          lastChannelsEditorText = editor->text;
        } else {
          lastChannelsEditorCursor = -1;
          lastChannelsEditorText.clear();
        }
      } else {
        editor->openOnEnter = false;
        editor->stopShortcutEnabled = false;
        editor->readOnly = false;
        editor->hideCursor = false;
        editor->style.fontSize = 14.f;
        editor->style.fontHeightOffset = BLUNCH_FONT_HEIGHT_BASE;
        editor->style.lineHeight = editor->box.size.y / 16.f;
        editor->style.lineHeightScale = 1.f;
        state = &browserEditorState;
        float browserPhase = std::fmod(
            (float)rack::system::getTime() * ComputerscareBlunch::CLOCK_HZ,
            1.f);
        blinkHigh = browserPhase < 0.5f;
        activeProgress = browserPhase;
      }

      const auto& palette = computerscare::text_editor::editorTheme(
          blunch ? blunch->editorTheme : 0);
      palette.apply(editor->style);
      state->highlights.clear();
      int lineCount = getLineCount(state->text);
      for (int zebraLine = 1; zebraLine < lineCount; zebraLine += 2) {
        BlunchLineInfo zebraLineInfo = getLineInfo(state->text, zebraLine);
        ComputerscareTextHighlight zebraHighlight;
        zebraHighlight.begin = zebraLineInfo.begin;
        zebraHighlight.end = zebraLineInfo.end;
        zebraHighlight.fullLine = true;
        zebraHighlight.background = palette.stripe;
        state->highlights.push_back(zebraHighlight);
      }
      if (blunch && blunch->showingChannelsView()) {
        int activeCount = blunch->selectedOutputChannelCount();
        for (int channel = activeCount;
             channel < ComputerscareBlunch::MAX_POLY_CHANNELS; ++channel) {
          BlunchLineInfo row = getLineInfo(state->text, channel);
          ComputerscareTextHighlight inactive;
          inactive.begin = row.begin;
          inactive.end = row.end;
          inactive.fullLine = true;
          inactive.italic = true;
          inactive.textOpacity = .65f;
          inactive.background =
              channel % 2 ? palette.inactiveOdd : palette.inactiveEven;
          state->highlights.push_back(inactive);
        }
      }
      if (blunch && blunch->showingChannelsView()) {
        for (int ch = 0; ch < ComputerscareBlunch::MAX_POLY_CHANNELS; ++ch) {
          unsigned targets = blunch->controlSelection.targets();
          if (!(targets & (1u << ch))) continue;
          if (editor->cursor == editor->selection && !(targets & (targets - 1)))
            continue;
          BlunchLineInfo row = getLineInfo(state->text, ch);
          ComputerscareTextHighlight selected;
          selected.begin = row.begin;
          selected.end = row.end;
          if (editor->cursor != editor->selection) {
            selected.begin = std::max(
                row.begin, std::min(editor->cursor, editor->selection));
            selected.end =
                std::min(row.end, std::max(editor->cursor, editor->selection));
          }
          selected.fullLine = false;
          selected.background = nvgTransRGBA(palette.selection, 85);
          state->highlights.push_back(selected);
        }
      }
      int line = editor->getCursorLine();
      BlunchLineInfo lineInfo = getLineInfo(state->text, line);
      ComputerscareTextHighlight focusHighlight;
      focusHighlight.begin = lineInfo.begin;
      focusHighlight.end = lineInfo.end;
      focusHighlight.fullLine = !(blunch && blunch->showingChannelsView());
      focusHighlight.background = palette.focus;

      if (blunch && blunch->showingChannelsView())
        focusHighlight.hasBackground = false;
      state->highlights.push_back(focusHighlight);
      if (blunch) {
        for (int row = 0; row < lineCount; ++row) {
          int ch = blunch->showingChannelsView() ? row : blunch->focusedChannel;
          int sourceLine = blunch->showingChannelsView()
                               ? blunch->channelOverviewLine(ch)
                               : row;
          if (ch >= ComputerscareBlunch::MAX_POLY_CHANNELS) continue;
          auto info = getLineInfo(state->text, row);
          if (blunch->visibleLayer() == ComputerscareBlunch::NEXT &&
              !blunch->pendingFormulas[ch].lines.count(sourceLine)) {
            ComputerscareTextHighlight fallback;
            fallback.begin = info.begin;
            fallback.end = info.end;
            fallback.hasBackground = false;
            fallback.textOpacity = .55f;
            state->highlights.push_back(fallback);
          }
          if (blunch->visibleLayer() == ComputerscareBlunch::DRAFT &&
              blunch->lineHasDraft(ch, sourceLine) &&
              info.text == blunch->lineVersion(ch, sourceLine,
                                               ComputerscareBlunch::DRAFT)) {
            std::string base =
                blunch->lineVersion(ch, sourceLine, ComputerscareBlunch::NEXT);
            int first = 0, end = int(info.text.size()),
                baseEnd = int(base.size());
            while (first < end && first < baseEnd &&
                   info.text[first] == base[first])
              ++first;
            while (end > first && baseEnd > first &&
                   info.text[end - 1] == base[baseEnd - 1]) {
              --end;
              --baseEnd;
            }
            ComputerscareTextHighlight changed;
            changed.begin = info.begin + first;
            changed.end = info.begin + end;
            changed.hasBackground = false;
            changed.hasForeground = true;
            changed.foreground = palette.yellow;
            state->highlights.push_back(changed);
          }
        }
      }
      bool showingSequenceView = !blunch || blunch->showingSequenceView();
      bool showingPendingActiveLine =
          blunch && showingSequenceView &&
          getLineInfo(state->text, blunch->activeSequencer().activeLine).text !=
              blunch->activeSequencer().activeLineText;
      bool showingInvalidActiveLine =
          blunch && showingSequenceView &&
          blunch->visibleLayer() == ComputerscareBlunch::DRAFT &&
          blunch->errorLine == blunch->activeSequencer().activeLine;
      if (blunch && showingSequenceView && blunch->errorLine >= 0) {
        BlunchLineInfo errorLineInfo =
            getLineInfo(state->text, blunch->errorLine);
        float errorPulse =
            0.5f + 0.5f * std::sin((float)rack::system::getTime() * 4.25f);
        ComputerscareTextHighlight errorHighlight;
        errorHighlight.begin = errorLineInfo.begin;
        errorHighlight.end = errorLineInfo.end;
        errorHighlight.fullLine = true;
        errorHighlight.background = nvgRGBA(
            0xc4, 0x34, 0x21, (unsigned char)(0x2c + errorPulse * 0x24));
        state->highlights.push_back(errorHighlight);
      }
      if (blunch && blunch->showingChannelsView()) {
        for (int channel = 0; channel < ComputerscareBlunch::MAX_POLY_CHANNELS;
             channel++) {
          const BlunchSequencerRuntime& channelSequencer =
              blunch->sequencerForChannel(channel);
          BlunchLineInfo channelLineInfo = getLineInfo(state->text, channel);
          BlunchLineInfo sourceLineInfo =
              getLineInfo(blunch->layerPage(channel, ComputerscareBlunch::NOW),
                          channelSequencer.activeLine);
          if (blunch->channelPlaying(channel) &&
              channelLineInfo.text == channelSequencer.activeLineText)
            addBlunchSequencerHighlights(state->highlights, channelSequencer,
                                         sourceLineInfo, channelLineInfo, true,
                                         blunch->playbackDisplayStyle,
                                         blunch->playbackBars, palette);
        }
      } else if (blunch) {
        BlunchLineInfo sourceLineInfo = getLineInfo(
            blunch->layerPage(blunch->focusedChannel, ComputerscareBlunch::NOW),
            blunch->activeSequencer().activeLine);
        if (blunch->channelPlaying(blunch->focusedChannel) &&
            !showingPendingActiveLine && !showingInvalidActiveLine) {
          addBlunchSequencerHighlights(
              state->highlights, blunch->activeSequencer(), sourceLineInfo,
              getLineInfo(state->text, blunch->activeSequencer().activeLine),
              true, blunch->playbackDisplayStyle, blunch->playbackBars,
              palette);
        }
      } else {
        ComputerscareTextHighlight activeHighlight;
        activeHighlight.begin = lineInfo.begin;
        activeHighlight.end = lineInfo.end;
        activeHighlight.hasBackground = blinkHigh;
        activeHighlight.background = nvgRGBA(0xc8, 0x9f, 0x16, 0x66);
        activeHighlight.hasBorder = false;
        activeHighlight.backgroundDistortion = 2.f;
        activeHighlight.borderWidth = .8f;
        activeHighlight.borderDistortion = .75f;
        activeHighlight.border = nvgRGBA(0xff, 0xee, 0x9a, 0xdd);
        activeHighlight.hasProgress = showingSequenceView;
        activeHighlight.progress = activeProgress;
        activeHighlight.progressColor = COLOR_COMPUTERSCARE_GREEN;
        if (activeHighlight.begin < activeHighlight.end) {
          state->highlights.push_back(activeHighlight);
        }
      }
    }
  }

  void drawLayer(const DrawArgs& args, int layer) override {
    BlunchStateLock stateGuard(dynamic_cast<ComputerscareBlunch*>(module));
    ModuleWidget::drawLayer(args, layer);
    if (layer != 1) {
      return;
    }

    ComputerscareBlunch* blunch = dynamic_cast<ComputerscareBlunch*>(module);
    if ((settings && settings->opened) || !blunch || !editor ||
        !blunch->showingChannelsView()) {
      return;
    }

    double elapsed = rack::system::getTime() - channelsIndicatorStartTime;
    if (elapsed < 0.0 || elapsed > 1.0) {
      return;
    }

    std::shared_ptr<Font> font =
        APP->window->loadFont(asset::system(editor->style.fontPath));
    if (!font || font->handle < 0) {
      font = APP->window->uiFont;
    }
    if (!font || font->handle < 0) {
      return;
    }

    nvgSave(args.vg);
    nvgTranslate(args.vg, editor->box.pos.x, editor->box.pos.y);
    nvgScissor(args.vg, 0.f, 0.f, editor->box.size.x, editor->box.size.y);
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, std::max(6.f, editor->style.fontSize));
    nvgTextLetterSpacing(args.vg, editor->style.letterSpacing);
    nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);

    float fontScaleX = std::max(0.5f, 1.f + editor->style.fontWidthOffset);
    float fontScaleY = std::max(0.5f, 1.f + editor->style.fontHeightOffset);
    Vec scaledBox(editor->box.size.x / fontScaleX,
                  editor->box.size.y / fontScaleY);
    nvgScale(args.vg, fontScaleX, fontScaleY);
    ComputerscareTextEditorLayout layout = ComputerscareTextEditorLayout::build(
        args.vg, editor->text, scaledBox, editor->style);
    if (!layout.rows.empty()) {
      int rowIndex = std::max(
          0, std::min(channelsIndicatorChannel, (int)layout.rows.size() - 1));
      const ComputerscareTextEditorLayoutRow& row = layout.rows[rowIndex];
      float alpha = std::max(0.f, std::min(1.f, 1.f - (float)elapsed));
      std::string number = std::to_string(channelsIndicatorChannel + 1);

      nvgFontFaceId(args.vg, font->handle);
      nvgFontSize(args.vg, std::max(14.f, editor->style.fontSize + 7.f));
      nvgTextLetterSpacing(args.vg, 0.f);
      nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
      nvgFillColor(args.vg,
                   nvgRGBA(0x24, 0xc9, 0xa6, (unsigned char)(0xee * alpha)));
      nvgText(args.vg, scaledBox.x - 9.f,
              row.top + layout.metrics.lineHeight * 0.5f + .5f, number.c_str(),
              NULL);
    }

    nvgResetScissor(args.vg);
    nvgRestore(args.vg);
  }

  void onHoverKey(const HoverKeyEvent& e) override {
    BlunchStateLock stateGuard(dynamic_cast<ComputerscareBlunch*>(module));
    if (module && !e.isConsumed() && e.key == GLFW_KEY_F8 &&
        !(e.mods & RACK_MOD_MASK)) {
      if (e.action == GLFW_PRESS) toggleSettings();
      e.consume(this);
      return;
    }
    if (settings && settings->opened) {
      if (!e.isConsumed()) settings->key(e);
      return;
    }
    if ((module && blunchShortcutHelpHeld()) ||
        computerscare::blunch::isShortcutHelpKey(e.key, e.keyName, e.mods)) {
      e.consume(this);
      return;
    }
    auto* blunchControl = dynamic_cast<ComputerscareBlunch*>(module);
    if (!e.isConsumed() && blunchControl && editor &&
        APP->event->getSelectedWidget() == editor &&
        blunchControl->handleLayerKey(e.key, e.mods, e.action)) {
      e.consume(this);
      return;
    }

    if (!e.isConsumed() && editor &&
        APP->event->getSelectedWidget() == editor && !editor->readOnly &&
        (e.mods & RACK_MOD_CTRL) &&
        (e.key == GLFW_KEY_Z || e.key == GLFW_KEY_Y)) {
      if (e.action == GLFW_PRESS || e.action == GLFW_REPEAT) {
        if (e.key == GLFW_KEY_Y || (e.mods & GLFW_MOD_SHIFT))
          editor->redo();
        else
          editor->undo();
      }
      e.consume(this);
      return;
    }
    if (computerscare::blunch::isRunToggleShortcut(e.key, e.keyName, e.mods)) {
      if (e.action == GLFW_PRESS) {
        ComputerscareBlunch* blunch =
            dynamic_cast<ComputerscareBlunch*>(module);
        if (blunch) {
          blunch->toggleRunParam();
        }
      }
      e.consume(this);
      return;
    }
    if (computerscare::blunch::isHardStopShortcut(e.key, e.keyName, e.mods)) {
      if (e.action == GLFW_PRESS) {
        ComputerscareBlunch* blunch =
            dynamic_cast<ComputerscareBlunch*>(module);
        if (blunch) {
          blunch->params[ComputerscareBlunch::RUN_PARAM].setValue(0.f);
        }
      }
      e.consume(this);
      return;
    }
    ModuleWidget::onHoverKey(e);
  }

  void appendContextMenu(Menu* menu) override {
    BlunchStateLock stateGuard(dynamic_cast<ComputerscareBlunch*>(module));
    ComputerscareBlunch* blunch = dynamic_cast<ComputerscareBlunch*>(module);
    if (!blunch) {
      return;
    }

    computerscare::appendVisualPanelMenu(
        menu, blunch->compactUi,
        [blunch](bool compact) { blunch->compactUi = compact; });
    auto entries = blunchSettings(blunch);
    computerscare::appendTerminalSettings(menu, {entries[1], entries[3]});
    menu->addChild(new MenuSeparator());
    if (!blunch->randomTemplateError.empty())
      menu->addChild(
          createMenuLabel("Random templates: " + blunch->randomTemplateError));
    computerscare::appendTerminalSettings(menu, entries[0].children);
    computerscare::appendTerminalSettings(menu, {entries[2]});
    menu->addChild(new MenuSeparator());
    menu->addChild(createSubmenuItem("Visual", "", [=](Menu* visual) {
      const char* styles[] = {"Full", "Minimal", "Text", "Off", "Border"};
      visual->addChild(createSubmenuItem(
          "Blinkers", styles[blunch->playbackDisplayStyle], [=](Menu* submenu) {
            const char* names[] = {"Full", "Minimal", "Text", "Off", "Border"};
            for (int i : {0, 1, 2, 4, 3})
              submenu->addChild(createCheckMenuItem(
                  names[i], "",
                  [=]() { return blunch->playbackDisplayStyle == i; },
                  [=]() { blunch->playbackDisplayStyle = i; }));
          }));
      visual->addChild(
          createBoolPtrMenuItem("Bars", "", &blunch->playbackBars));
    }));
    menu->addChild(createSubmenuItem("Editor", "", [=](Menu* submenu) {
      submenu->addChild(createSubmenuItem(
          "Theme",
          computerscare::text_editor::editorTheme(blunch->editorTheme).name,
          [=](Menu* themes) {
            for (int i : {1, 2, 0, 3}) {
              const auto& palette = computerscare::text_editor::editorTheme(i);
              themes->addChild(createCheckMenuItem(
                  std::string(palette.name) + " (" + palette.description + ")",
                  "", [=]() { return blunch->editorTheme == i; },
                  [=]() { blunch->editorTheme = i; }));
            }
          }));
      submenu->addChild(new MenuSeparator());
      submenu->addChild(new MenuParamSlider(
          blunch
              ->paramQuantities[ComputerscareBlunch::EDITOR_FONT_SIZE_PARAM]));
      submenu->addChild(new MenuParamSlider(
          blunch
              ->paramQuantities[ComputerscareBlunch::EDITOR_FONT_WIDTH_PARAM]));
      submenu->addChild(new MenuParamSlider(
          blunch->paramQuantities
              [ComputerscareBlunch::EDITOR_FONT_HEIGHT_PARAM]));
      submenu->addChild(new MenuSeparator());
      submenu->addChild(createBoolPtrMenuItem("Steady line height", "",
                                              &blunch->editorFitLines));
      submenu->addChild(new BlunchLineHeightSlider(blunch));
      submenu->addChild(new MenuSeparator());
      submenu->addChild(new MenuParamSlider(
          blunch->paramQuantities
              [ComputerscareBlunch::EDITOR_LETTER_SPACING_PARAM]));
      submenu->addChild(createBoolPtrMenuItem("Line wrapping", "",
                                              &blunch->editorLineWrapping));
    }));
  }
};

Model* modelComputerscareBlunch =
    createModel<ComputerscareBlunch, ComputerscareBlunchWidget>(
        "computerscare-blunch");
