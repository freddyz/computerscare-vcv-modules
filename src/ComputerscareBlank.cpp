#include <dirent.h>
#include <osdialog.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <random>
#include <settings.hpp>
#include <sstream>
#include <thread>

#include "Computerscare.hpp"
#include "ComputerscareResizableHandle.hpp"
#include "CustomBlankFunctions.hpp"
#include "ImagePathHelpers.hpp"
#include "animatedGif.hpp"

struct ComputerscareBlank : ComputerscareMenuParamModule {
  bool loading = true;
  bool loadedJSON = false;
  bool jsonFlag = false;

  bool ready = false;
  std::string path;
  std::string parentDirectory;

  std::vector<std::string> paths;
  std::vector<std::string> catalog;
  int fileIndexInCatalog = 0;
  unsigned int numFilesInCatalog = 0;

  float width = 120;
  float height = 380;
  int rotation = 0;
  bool invertY = true;
  float zoomX = 1.f;
  float zoomY = 1.f;
  float xOffset = 0.f;
  float yOffset = 0.f;
  int imageFitEnum = 0;
  bool hidePanel = false;
  int currentFrame = 0;
  int mappedFrame = 0;
  int numFrames = 0;
  int sampleCounter = 0;
  float frameDelay = .5;
  std::vector<float> frameDelays;
  std::vector<int> frameMapForScan;
  std::vector<int> shuffledFrames;
  std::vector<float> gifDurationsForPingPong;
  std::vector<int> framesForward;
  std::vector<int> framesReverse;
  std::vector<int> framesPingpong;

  std::vector<std::vector<int>> frameScripts;

  float totalGifDuration = 0.f;

  int samplesDelay = 10000;
  int speed = 100000;
  int imageStatus = 0;
  bool scrubbing = false;
  int scrubFrame = 0;

  int pingPongDirection = 1;

  float speedFactor = 1.f;

  float zeroOffset = 0.f;

  bool tick = false;
  float lastShuffle = 2.f;
  bool crossfadeActive = false;
  bool crossfadePending = false;
  float crossfadeElapsed = 0.f;

  float lastZoom = -100;
  int zoomCheckInterval = 5000;
  int zoomCheckCounter = 0;
  bool pauseAnimation = true;
  bool fitResetPending = false;

  /*
          uninitialized: 0
          gif: 1
          not gif: 2
          error:3
  */

  bool expanderConnected = false;

  int clockMode = CLOCK_MODE_SYNC;
  bool clockConnected = false;
  bool resetConnected = false;
  bool nextFileInputConnected = false;

  std::vector<std::string> animationModeDescriptions;
  std::vector<std::string> endBehaviorDescriptions;
  std::vector<std::string> nextFileDescriptions;

  dsp::SchmittTrigger clockTrigger;
  dsp::SchmittTrigger resetTrigger;
  dsp::SchmittTrigger resetButtonTrigger;

  dsp::SchmittTrigger nextFileTrigger;
  dsp::SchmittTrigger nextFileButtonTrigger;

  dsp::Timer syncTimer;
  dsp::Timer slideshowTimer;

  dsp::PulseGenerator resetTriggerPulse;

  ComputerscareSVGPanel* panelRef = nullptr;

  float leftMessages[2][11] = {};

  enum ClockModes { CLOCK_MODE_SYNC, CLOCK_MODE_SCAN, CLOCK_MODE_FRAME };

  enum AnimationModes {
    ANIMATION_FORWARD,
    ANIMATION_REVERSE,
    ANIMATION_PINGPONG,
    ANIMATION_SHUFFLE,
    ANIMATION_RANDOM
  };
  enum ParamIds {
    ANIMATION_SPEED,
    ANIMATION_ENABLED,
    CONSTANT_FRAME_DELAY,
    ANIMATION_MODE,
    END_BEHAVIOR,
    SHUFFLE_SEED,
    NEXT_FILE_BEHAVIOR,
    SLIDESHOW_ACTIVE,
    SLIDESHOW_TIME,
    LIGHT_WIDGET_MODE,
    CROSSFADE_ENABLED,
    CROSSFADE_TIME,
    NUM_PARAMS
  };
  enum InputIds { NUM_INPUTS };
  enum OutputIds { NUM_OUTPUTS };
  enum LightIds { NUM_LIGHTS };

  ComputerscareBlank() {
    animationModeDescriptions.push_back("Forward");
    animationModeDescriptions.push_back("Reverse");
    animationModeDescriptions.push_back("Ping Pong");
    animationModeDescriptions.push_back("Random Shuffled");
    animationModeDescriptions.push_back("Full Random");

    endBehaviorDescriptions.push_back("Repeat");
    endBehaviorDescriptions.push_back("Stop");
    endBehaviorDescriptions.push_back("Select Random");
    endBehaviorDescriptions.push_back("Load Next");
    endBehaviorDescriptions.push_back("Load Previous");

    nextFileDescriptions.push_back(
        "Load Next (Alphabetical) File in Directory");
    nextFileDescriptions.push_back(
        "Load Previous (Alphabetical) File in Directory");
    nextFileDescriptions.push_back("Load Random File from Directory");

    config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
    // Preserve unused IDs so saved parameter mappings keep their indices.
    configParam(END_BEHAVIOR, 0.f, 0.f, 0.f, "Unused")->randomizeEnabled =
        false;

    configMenuParam(ANIMATION_SPEED, -1.f, 1.f, 0.f, "Animation Speed", 2, "x",
                    20.f);
    configParam(ANIMATION_ENABLED, 0.f, 1.f, 1.f, "Animation Enabled");
    configParam(CONSTANT_FRAME_DELAY, 0.f, 1.f, 0.f, "Constant Frame Delay");
    configMenuParam(ANIMATION_MODE, 0.f, "Animation Mode",
                    animationModeDescriptions);
    configMenuParam(NEXT_FILE_BEHAVIOR, 0.f,
                    "Next File Trigger / Button Behavior",
                    nextFileDescriptions);
    configMenuParam(SHUFFLE_SEED, 0.f, 1.f, 0.5f, "Shuffle Seed", 2);

    configParam(SLIDESHOW_ACTIVE, 0.f, 1.f, 0.f, "Slideshow Enabled");
    configMenuParam(SLIDESHOW_TIME, 0.f, 1.f, 0.200948f, "Slideshow Time", 2,
                    " s", 400.f, 3.f);
    configParam(CROSSFADE_ENABLED, 0.f, 1.f, 1.f, "Crossfade Enabled");
    configMenuParam(CROSSFADE_TIME, 0.f, 1.f, 0.1f, "Crossfade Time", 2, " s",
                    0.f, 5.f);
    configParam(LIGHT_WIDGET_MODE, 0.f, 1.f, 0.f,
                "Keep image fully opaque when dimming room lights");

    paths.push_back("empty");

    leftExpander.producerMessage = leftMessages[0];
    leftExpander.consumerMessage = leftMessages[1];
  }
  void process(const ProcessArgs& args) override {
    if (imageStatus == 1) {
      sampleCounter++;
      zoomCheckCounter++;
      if (zoomCheckCounter > zoomCheckInterval) {
        float zoom = APP->scene->rackScroll->getZoom();
        if (zoom != lastZoom) {
          pauseAnimation = true;
        } else {
          pauseAnimation = false;
        }
        lastZoom = zoom;
        zoomCheckCounter = 0;
      }
    }

    if (params[SLIDESHOW_ACTIVE].getValue()) {
      // float dTime = exp(5 * params[SLIDESHOW_TIME].getValue());
      float dTime = 3 * std::pow(400.f, params[SLIDESHOW_TIME].getValue());
      if (slideshowTimer.process(args.sampleTime) > dTime) {
        checkAndPerformEndAction(true);
        slideshowTimer.reset();
      }
    }

    if (crossfadeActive) {
      crossfadeElapsed += args.sampleTime;
      if (crossfadeElapsed >= getCrossfadeTime()) {
        crossfadeActive = false;
        crossfadePending = false;
      }
    }

    samplesDelay = frameDelay * args.sampleRate;

    bool shouldAdvanceAnimation = false;
    bool clockTriggered = false;

    if (ready && leftExpander.module &&
        leftExpander.module->model == modelComputerscareBlankExpander) {
      expanderConnected = true;
      // me
      float* messageToSendToExpander =
          (float*)leftExpander.module->rightExpander.producerMessage;

      float* messageFromExpander = (float*)leftExpander.consumerMessage;

      clockMode = messageFromExpander[0];
      clockConnected = messageFromExpander[1];
      resetConnected = messageFromExpander[3];
      nextFileInputConnected = messageFromExpander[5];

      zeroOffset = messageFromExpander[7];

      scrubbing = messageFromExpander[8];

      updateScrubFrame();

      bool resetTriggered = false;
      bool resetTimerHigh = false;

      if (resetConnected) {
        if (resetTrigger.process(messageFromExpander[4])) {
          resetTriggered = true;

          resetTriggerPulse.trigger(1e-3f);
        }
      }

      resetTimerHigh = resetTriggerPulse.process(args.sampleTime);

      if (clockConnected) {
        clockTriggered = clockTrigger.process(messageFromExpander[2]);
        if (clockMode == CLOCK_MODE_SYNC) {
          // sync
          float currentSyncTime = syncTimer.process(args.sampleTime);
          if (clockTriggered) {
            syncTimer.reset();
            setSyncTime(currentSyncTime);
            if (params[ANIMATION_ENABLED].getValue()) {
              goToFrame(0);
            }
          }
        }

        else if (clockMode == CLOCK_MODE_SCAN) {
          // scan
          float scanPosition = messageFromExpander[2];
          scanToPosition(scanPosition);
        } else if (clockMode == CLOCK_MODE_FRAME) {
          // frame advance
          // should be ignored if being reset
          shouldAdvanceAnimation = clockTriggered && !resetTimerHigh;
        }
      }

      if (nextFileInputConnected) {
        if (nextFileTrigger.process(messageFromExpander[6])) {
          checkAndPerformEndAction(true);
        }
      }

      if (nextFileButtonTrigger.process(messageFromExpander[10])) {
        checkAndPerformEndAction(true);
      }

      if (resetTriggered) {
        goToFrame(0);
      }
      if (resetButtonTrigger.process(messageFromExpander[9])) {
        goToFrame(0);
      }

      messageToSendToExpander[0] = float(currentFrame);
      messageToSendToExpander[1] = float(numFrames);
      messageToSendToExpander[2] = float(mappedFrame);
      messageToSendToExpander[3] = float(scrubFrame);
      messageToSendToExpander[4] = float(tick);

      // Flip messages at the end of the timestep
      leftExpander.module->rightExpander.messageFlipRequested = true;
    } else {
      expanderConnected = false;
    }

    if (expanderConnected && clockConnected &&
        (clockMode == CLOCK_MODE_FRAME)) {
      // no-op for frame mode for some reason?
    } else {
      if (sampleCounter > samplesDelay) {
        sampleCounter = 0;
        shouldAdvanceAnimation = true;
      }
    }
    if (numFrames > 1) {
      if (params[ANIMATION_ENABLED].getValue() && shouldAdvanceAnimation) {
        tickAnimation();
        // checkAndPerformEndAction();
      }
    } else {
      if ((clockTriggered &&
           (clockConnected && clockMode == CLOCK_MODE_SYNC)) ||
          numFrames > 1) {
        if (currentFrame == 0) {
          // checkAndPerformEndAction();
        }
      }
    }
  }

  bool getLightWidgetMode() { return params[LIGHT_WIDGET_MODE].getValue(); }
  bool getCrossfadeEnabled() {
    return params[CROSSFADE_ENABLED].getValue() > 0.f;
  }
  float getCrossfadeTime() { return 5.f * params[CROSSFADE_TIME].getValue(); }
  float getCrossfadeAlpha() {
    float crossfadeTime = getCrossfadeTime();
    if (!crossfadeActive || crossfadeTime <= 0.f) return 1.f;
    return clamp(crossfadeElapsed / crossfadeTime, 0.f, 1.f);
  }
  void startCrossfade() {
    float crossfadeTime = getCrossfadeTime();
    crossfadeActive = getCrossfadeEnabled() && crossfadeTime > 0.f;
    crossfadePending = crossfadeActive;
    crossfadeElapsed = 0.f;
  }
  void updateScrubFrame() {
    if (ready) {
      scrubFrame = mapBlankFrameOffset(zeroOffset, numFrames);
    }
  }

  void onReset() override {
    params[CROSSFADE_ENABLED].setValue(1.f);
    if (imageFitEnum == 3) {
      zoomX = 1;
      zoomY = 1;
      xOffset = 0;
      yOffset = 0;
    } else {
      fitResetPending = true;
    }
  }
  void loadImageDialog(int index = 0) {
    std::string dir = this->paths[index].empty()
                          ? asset::user("../")
                          : asset::user(this->paths[index]);
    std::string path = computerscareOpenImageDialog(dir.c_str());
    if (path.empty()) return;
    setPath(path);
    jsonFlag = false;
  }
  bool isSupportedImagePath(const std::string& path) {
    return computerscareIsSupportedImagePath(path);
  }
  void setContainingDirectory(int index = 0) {
    std::string dir = system::getDirectory(asset::user(paths[index]));
    std::string currentImageFullpath;
    parentDirectory = dir;

    int imageIndex = 0;
    ;

    struct dirent* dirp = NULL;
    DIR* rep = NULL;
    rep = opendir(dir.c_str());
    catalog.clear();

    if (rep) {
      while ((dirp = readdir(rep)) != NULL) {
        std::string name = dirp->d_name;

        currentImageFullpath = parentDirectory + "/" + name;
        if (isSupportedImagePath(currentImageFullpath) &&
            system::isFile(currentImageFullpath)) {
          catalog.push_back(currentImageFullpath);
          if (currentImageFullpath == paths[index]) {
            fileIndexInCatalog = imageIndex;
          }
          imageIndex++;
        }
      }
      closedir(rep);
    }
    numFilesInCatalog = catalog.size();
  }

  void loadRandomGif() {
    setContainingDirectory();
    if (numFilesInCatalog > 0) {
      fileIndexInCatalog = floor(random::uniform() * numFilesInCatalog);
      loadNewFileByIndex();
    }
  }

  void loadNewFileByIndex() {
    if (numFilesInCatalog > 0 && fileIndexInCatalog >= 0 &&
        fileIndexInCatalog < (int)numFilesInCatalog &&
        system::isFile(catalog[fileIndexInCatalog])) {
      setPath(catalog[fileIndexInCatalog], 0, true);
    }
  }
  void nextFileInCatalog() {
    setContainingDirectory();
    if (numFilesInCatalog > 0) {
      fileIndexInCatalog++;
      fileIndexInCatalog %= numFilesInCatalog;
      loadNewFileByIndex();
    }
  }
  void prevFileInCatalog() {
    setContainingDirectory();
    if (numFilesInCatalog > 0) {
      fileIndexInCatalog--;
      fileIndexInCatalog += numFilesInCatalog;
      fileIndexInCatalog %= numFilesInCatalog;
      loadNewFileByIndex();
    }
  }
  void goToFileInCatelog(int index) {
    setContainingDirectory();
    if (numFilesInCatalog == 0) return;
    fileIndexInCatalog = index;
    fileIndexInCatalog %= numFilesInCatalog;
    loadNewFileByIndex();
  }

  void setPath(std::string path, int index = 0, bool crossfade = false) {
    if (crossfade && index == 0 && path != paths[index]) {
      startCrossfade();
    }
    bool noImagePath = path.empty() || path == "empty";
    numFrames = 0;
    paths[index] = noImagePath ? "empty" : path;
    this->path = noImagePath ? "" : path;
    currentFrame = 0;
    mappedFrame = 0;
    ready = false;
    imageStatus = 0;
  }
  bool hasImagePath() const {
    return paths.size() > 0 && !paths[0].empty() && paths[0] != "empty";
  }
  void setFrameCount(int frameCount) { numFrames = frameCount; }
  void setImageStatus(int status) { imageStatus = status; }
  void setSyncTime(float syncDuration) {
    bool constantFrameDelay = params[CONSTANT_FRAME_DELAY].getValue() == 1;
    if (params[ANIMATION_MODE].getValue() == ANIMATION_PINGPONG) {
      if (numFrames > 1) {
        float totalDurationForCurrentZeroOffset =
            gifDurationsForPingPong[mapBlankFrameOffset(zeroOffset, numFrames)];
        if (constantFrameDelay) {
          speedFactor = (2 * numFrames - 2) * defaultFrameDelayCentiseconds /
                        syncDuration / 100;
        } else {
          speedFactor = totalDurationForCurrentZeroOffset / syncDuration;
        }
      }
    } else {  // all other modes
      if (constantFrameDelay) {
        speedFactor =
            numFrames * defaultFrameDelayCentiseconds / syncDuration / 100;
      } else {
        speedFactor = totalGifDuration / syncDuration;
      }
    }
  }
  void setFrameDelay(float frameDelaySeconds) {
    float speedKnob = std::pow(20.f, params[ANIMATION_SPEED].getValue());
    float appliedSpeedDivisor = 1;
    float base = frameDelaySeconds;

    if (expanderConnected && clockConnected && (clockMode == CLOCK_MODE_SYNC)) {
      appliedSpeedDivisor = speedFactor;
    } else {
      appliedSpeedDivisor = speedKnob;
    }

    if (params[CONSTANT_FRAME_DELAY].getValue()) {
      frameDelay = defaultFrameDelayCentiseconds / appliedSpeedDivisor / 100;
    } else {
      frameDelay = base / appliedSpeedDivisor;
    }
  }
  void setFrameDelays(std::vector<float> frameDelaysSeconds) {
    frameDelays = frameDelaysSeconds;
    setFrameMap();
    setFrameShuffle();
    setRegularFrameOrders();

    frameScripts.resize(0);
    frameScripts.push_back(framesForward);
    frameScripts.push_back(framesReverse);
    frameScripts.push_back(framesPingpong);
    frameScripts.push_back(shuffledFrames);
    frameScripts.push_back(framesForward);
  }
  void setReady(bool v) { ready = v; }
  void setFrameMap() {
    frameMapForScan.resize(0);

    //  tokenStack.insert(tokenStack.end(), terminalStack.begin(),
    //  terminalStack.end());

    for (unsigned int i = 0; i < frameDelays.size(); i++) {
      int currentCentiseconds = (int)(frameDelays[i] * 100);
      for (int j = 0; j < currentCentiseconds; j++) {
        frameMapForScan.push_back(i);
      }
    }
  }
  void setFrameShuffle() {
    shuffledFrames.resize(0);
    for (int i = 0; i < numFrames; i++) {
      shuffledFrames.push_back(i);
    }
    unsigned seed = (unsigned)(floor(params[SHUFFLE_SEED].getValue() * 999101));

    std::shuffle(std::begin(shuffledFrames), std::end(shuffledFrames),
                 std::default_random_engine(seed));
  }
  void setRegularFrameOrders() {
    framesForward.resize(0);
    framesReverse.resize(0);
    framesPingpong.resize(0);
    for (int i = 0; i < numFrames; i++) {
      framesForward.push_back(i);
      framesReverse.push_back(numFrames - i - 1);
      framesPingpong.push_back(i);
    }
    framesPingpong.insert(framesPingpong.end(), framesReverse.begin() + 1,
                          framesReverse.end() - 1);
  }
  void setTotalGifDuration(float totalDuration) {
    totalGifDuration = totalDuration;
  }
  void setTotalGifDurationIfInPingPongMode(std::vector<float> durs) {
    /* the gif has a different total pingpong duration depending on where the
       reset frame is eg a gif with frame durations: 1) 100 2) 5 3) 5 4) 5

            if ponging around frame 1 has duration: 100(1)+ 5(2) + 5(3) + 5(4) +
       5(3) + 5(2) = 125

            but if ponging around frame 3: 5(3) + 5(4) + 100(1) + 5(2) + 100(1)
       + 5(4) = 240

    */
    gifDurationsForPingPong = durs;
  }
  std::string getPath() {
    // return numFrames > 0 ? paths[currentFrame] : "";
    return paths[0];
  }

  /*
  enum AnimationModes {
          ANIMATION_FORWARD,
          ANIMATION_REVERSE,
          ANIMATION_PINGPONG,
          ANIMATION_SHUFFLE,
          ANIMATION_RANDOM
  };
  */
  void tickAnimation() {
    if (numFrames > 1) {
      int animationMode = params[ANIMATION_MODE].getValue();

      bool onFinalFrame =
          currentFrame == (int)(frameScripts[animationMode].size() - 1);

      if (animationMode == ANIMATION_RANDOM) {
        onFinalFrame = false;
      }

      if (clockConnected && clockMode == CLOCK_MODE_SYNC && onFinalFrame) {
        // hold up animation back to 1st frame when controlled.  Wait for clock
        // signal
      } else {
        /*if (animationMode == ANIMATION_FORWARD || animationMode ==
        ANIMATION_SHUFFLE) { nextFrame(); } else if (animationMode ==
        ANIMATION_REVERSE)  { prevFrame();
        }
        else if (animationMode == ANIMATION_PINGPONG) {
                if (pingPongDirection == 1) {
                        nextFrame();
                } else {
                        prevFrame();
                }
        }*/
        nextFrame();
      }
      if (animationMode == ANIMATION_RANDOM) {
        goToRandomFrame();
      }
      tick = !tick;
      if (animationMode == ANIMATION_PINGPONG) {
        if (pingPongDirection == 1) {
          if (currentFrame == numFrames - 1) {
            pingPongDirection = -1;
          }
        } else {
          if (currentFrame == 0) {
            pingPongDirection = 1;
          }
        }
      }

      float shuf = params[SHUFFLE_SEED].getValue();
      if (shuf != lastShuffle) {
        setFrameShuffle();
      }
      lastShuffle = shuf;
    }
  }
  void checkAndPerformEndAction(bool forceEndAction = false) {
    if (currentFrame == 0 || forceEndAction) {
      int eb = params[NEXT_FILE_BEHAVIOR].getValue();

      if (eb == 0) {
        nextFileInCatalog();
      } else if (eb == 1) {
        prevFileInCatalog();
      } else if (eb == 2) {
        loadRandomGif();
      }
    }
  }
  void setCurrentFrameDelayFromTable() {
    if (ready) {
      setFrameDelay(frameDelays[mappedFrame]);
    }
  }
  void nextFrame() { goToFrame(currentFrame + 1); }
  void prevFrame() { goToFrame(currentFrame - 1); }
  void goToFrame(int frameNum) {
    if (numFrames && ready && frameNum != currentFrame) {
      int animationMode = params[ANIMATION_MODE].getValue();

      sampleCounter = 0;

      unsigned int numScriptFrames = frameScripts[animationMode].size();

      currentFrame = frameNum + numScriptFrames * 10;
      currentFrame %= numScriptFrames;
      mappedFrame = currentFrame;

      mappedFrame = frameScripts[animationMode][mappedFrame];
      mappedFrame +=
          mapBlankFrameOffset(zeroOffset, numFrames) + 10 * numFrames;
      mappedFrame %= numFrames;

      setCurrentFrameDelayFromTable();
    }
  }
  void goToRandomFrame() {
    int randFrame = (int)std::floor(random::uniform() * numFrames);
    goToFrame(randFrame);
  }
  void scanToPosition(float scanVoltage) {
    /* 0v = frame 0
            10.0v = frame n-1

    */
    if (ready && numFrames > 1) {
      int frameNum;
      float vu = (scanVoltage) / 10.01f;
      if (params[CONSTANT_FRAME_DELAY].getValue()) {
        frameNum = floor((vu)*numFrames);
      } else {
        // frameMapForScan
        frameNum = frameMapForScan[floor(vu * frameMapForScan.size())];
      }
      goToFrame(frameNum);
    }
  }
  void toggleAnimationEnabled() {
    float current = params[ANIMATION_ENABLED].getValue();
    if (current == 1.0) {
      params[ANIMATION_ENABLED].setValue(0);
    } else {
      params[ANIMATION_ENABLED].setValue(1);
    }
  }
  void toggleSlideshowEnabled() {
    float current = params[SLIDESHOW_ACTIVE].getValue();
    if (current == 1.0) {
      params[SLIDESHOW_ACTIVE].setValue(0);
    } else {
      params[SLIDESHOW_ACTIVE].setValue(1);
    }
  }
  json_t* dataToJson() override {
    json_t* rootJ = json_object();
    if (paths.size() > 0) {
      json_object_set_new(rootJ, "path", json_string(paths[0].c_str()));
    }

    json_object_set_new(rootJ, "width", json_real(width));
    json_object_set_new(rootJ, "imageFitEnum", json_integer(imageFitEnum));
    json_object_set_new(rootJ, "invertY", json_boolean(invertY));
    json_object_set_new(rootJ, "zoomX", json_real(zoomX));
    json_object_set_new(rootJ, "zoomY", json_real(zoomY));
    json_object_set_new(rootJ, "xOffset", json_real(xOffset));
    json_object_set_new(rootJ, "yOffset", json_real(yOffset));
    json_object_set_new(rootJ, "rotation", json_integer(rotation));
    json_object_set_new(rootJ, "hidePanel", json_boolean(hidePanel));
    return rootJ;
  }

  void dataFromJson(json_t* rootJ) override {
    json_t* pathJ = json_object_get(rootJ, "path");
    if (pathJ) {
      setPath(json_string_value(pathJ));
    }

    json_t* widthJ = json_object_get(rootJ, "width");
    if (widthJ) width = json_number_value(widthJ);
    json_t* imageFitEnumJ = json_object_get(rootJ, "imageFitEnum");
    if (imageFitEnumJ) {
      imageFitEnum = json_integer_value(imageFitEnumJ);
    }

    json_t* invertYJ = json_object_get(rootJ, "invertY");
    if (invertYJ) {
      invertY = json_is_true(invertYJ);
    }
    json_t* zoomXJ = json_object_get(rootJ, "zoomX");
    if (zoomXJ) {
      zoomX = json_number_value(zoomXJ);
    }
    json_t* zoomYJ = json_object_get(rootJ, "zoomY");
    if (zoomYJ) {
      zoomY = json_number_value(zoomYJ);
    }
    json_t* xOffsetJ = json_object_get(rootJ, "xOffset");
    if (xOffsetJ) {
      xOffset = json_number_value(xOffsetJ);
    }
    json_t* yOffsetJ = json_object_get(rootJ, "yOffset");
    if (yOffsetJ) {
      yOffset = json_number_value(yOffsetJ);
    }
    json_t* rotationJ = json_object_get(rootJ, "rotation");
    if (rotationJ) {
      rotation = json_integer_value(rotationJ);
    }
    json_t* hidePanelJ = json_object_get(rootJ, "hidePanel");
    if (hidePanelJ) {
      hidePanel = json_is_true(hidePanelJ);
    }
    fitResetPending = false;
    this->loading = false;
  }
};
struct LoadImageItem : MenuItem {
  ComputerscareBlank* blankModule;
  void onAction(const event::Action& e) override {
    blankModule->loadImageDialog();
  }
};
struct ImageFitModeItem : MenuItem {
  ComputerscareBlank* blank = nullptr;
  int imageFitEnum = 0;
  void onAction(const event::Action& e) override {
    blank->imageFitEnum = imageFitEnum;
  }
  void step() override {
    rightText = CHECKMARK(blank->imageFitEnum == imageFitEnum);
    MenuItem::step();
  }
};
struct InvertYMenuItem : MenuItem {
  ComputerscareBlank* blank = nullptr;
  InvertYMenuItem() {}
  void onAction(const event::Action& e) override {
    blank->invertY = !blank->invertY;
  }
  void step() override {
    rightText = blank->invertY ? "✔" : "";
    MenuItem::step();
  }
};
struct ssmi : MenuItem {
  int mySetVal = 1;
  ParamQuantity* myParamQuantity;
  ssmi(int i, ParamQuantity* pq) {
    mySetVal = i;
    myParamQuantity = pq;
  }

  void onAction(const event::Action& e) override {
    myParamQuantity->setValue(mySetVal);
    // pouter->setAll(mySetVal);
  }
  void step() override {
    rightText = myParamQuantity->getValue() == mySetVal ? "✔" : "";
    MenuItem::step();
  }
};
struct ParamSelectMenu : MenuItem {
  ParamQuantity* param;
  std::vector<std::string> options;

  Menu* createChildMenu() override {
    Menu* menu = new Menu;
    for (unsigned int i = 0; i < options.size(); i++) {
      ssmi* menuItem = new ssmi(i, param);
      menuItem->text = options[i];
      // menuItem->pouter = pouter;
      menu->addChild(menuItem);
    }
    return menu;
  }
  void step() override {
    rightText = "(" + options[param->getValue()] + ") " + RIGHT_ARROW;
    MenuItem::step();
  }
};
struct KeyboardControlChildMenu : MenuItem {
  ComputerscareBlank* blank;

  Menu* createChildMenu() override {
    Menu* menu = new Menu;
    menu->addChild(construct<MenuLabel>(&MenuLabel::text,
                                        "A,S,D,F: Translate image position"));
    menu->addChild(construct<MenuLabel>(&MenuLabel::text, "Z,X: Zoom in/out"));
    menu->addChild(
        construct<MenuLabel>(&MenuLabel::text, "J,L: Previous / next frame"));
    menu->addChild(
        construct<MenuLabel>(&MenuLabel::text, "K: Go to first frame"));

    menu->addChild(
        construct<MenuLabel>(&MenuLabel::text, "I: Go to random frame"));

    menu->addChild(construct<MenuLabel>(
        &MenuLabel::text,
        "[  (left square bracket): Load previous image from same directory"));
    menu->addChild(construct<MenuLabel>(
        &MenuLabel::text,
        "]  (right square bracket): Load next image from same directory"));
    menu->addChild(construct<MenuLabel>(
        &MenuLabel::text, "O: Load random image from same directory"));

    menu->addChild(
        construct<MenuLabel>(&MenuLabel::text, "P: Toggle animation on/off"));
    menu->addChild(
        construct<MenuLabel>(&MenuLabel::text, "M: Toggle slideshow on/off"));

    InvertYMenuItem* invertYMenuItem = new InvertYMenuItem();
    invertYMenuItem->text = "Invert Y-Axis";
    invertYMenuItem->blank = blank;
    menu->addChild(invertYMenuItem);

    return menu;
  }
};

struct CustomBlankGifPlayback {
  AnimatedGifBuddy gifBuddy;
  int imageHandle = 0;
  int imageWidth = 0;
  int imageHeight = 0;
  int scriptFrame = 0;
  int mappedFrame = 0;
  int frameCount = 0;
  int animationMode = 0;
  float zeroOffset = 0.f;
  float frameElapsed = 0.f;
  float crossfadeElapsed = 0.f;
  std::vector<float> frameDelays;
  std::vector<std::vector<int>> frameScripts;

  void clear() {
    if (gifBuddy.initialized) gifBuddy = {};
    imageHandle = 0;
    imageWidth = 0;
    imageHeight = 0;
    scriptFrame = 0;
    mappedFrame = 0;
    frameCount = 0;
    frameElapsed = 0.f;
    crossfadeElapsed = 0.f;
    frameDelays.clear();
    frameScripts.clear();
  }

  void capture(AnimatedGifBuddy sourceGifBuddy, int sourceImageHandle,
               int sourceImageWidth, int sourceImageHeight,
               int sourceScriptFrame, int sourceMappedFrame,
               ComputerscareBlank* module) {
    gifBuddy = sourceGifBuddy;
    imageHandle = sourceImageHandle;
    imageWidth = sourceImageWidth;
    imageHeight = sourceImageHeight;
    frameCount = gifBuddy.getFrameCount();
    scriptFrame = sourceScriptFrame;
    mappedFrame = sourceMappedFrame;
    animationMode =
        module ? module->params[ComputerscareBlank::ANIMATION_MODE].getValue()
               : 0;
    zeroOffset = module ? module->zeroOffset : 0.f;
    frameElapsed = 0.f;
    crossfadeElapsed = 0.f;
    frameDelays = gifBuddy.getAllFrameDelaysSeconds();
    frameScripts = module ? module->frameScripts : frameScripts;
  }

  bool isValid() const {
    return imageHandle > 0 && imageWidth > 0 && imageHeight > 0;
  }

  float frameDelay(ComputerscareBlank* module) const {
    float base = defaultFrameDelayCentiseconds / 100.f;
    if (mappedFrame >= 0 && mappedFrame < (int)frameDelays.size()) {
      base = frameDelays[mappedFrame];
    }

    float speedDivisor = 1.f;
    if (module && module->expanderConnected && module->clockConnected &&
        module->clockMode == ComputerscareBlank::CLOCK_MODE_SYNC) {
      speedDivisor = module->speedFactor;
    } else if (module) {
      speedDivisor = std::pow(
          20.f, module->params[ComputerscareBlank::ANIMATION_SPEED].getValue());
    }

    if (module &&
        module->params[ComputerscareBlank::CONSTANT_FRAME_DELAY].getValue()) {
      base = defaultFrameDelayCentiseconds / 100.f;
    }

    return speedDivisor > 0.f ? base / speedDivisor : base;
  }

  void mapCurrentFrame() {
    if (frameCount <= 0 || animationMode < 0 ||
        animationMode >= (int)frameScripts.size() ||
        frameScripts[animationMode].empty()) {
      mappedFrame = 0;
      return;
    }

    int numScriptFrames = frameScripts[animationMode].size();
    scriptFrame += numScriptFrames * 10;
    scriptFrame %= numScriptFrames;
    mappedFrame = frameScripts[animationMode][scriptFrame];
    mappedFrame +=
        mapBlankFrameOffset(zeroOffset, frameCount) + 10 * frameCount;
    mappedFrame %= frameCount;
  }

  void advance(NVGcontext* vg, ComputerscareBlank* module,
               float nextCrossfadeElapsed) {
    if (!isValid() || frameCount <= 1) return;

    float delta = nextCrossfadeElapsed - crossfadeElapsed;
    crossfadeElapsed = nextCrossfadeElapsed;
    if (delta < 0.f) delta = 0.f;
    frameElapsed += delta;

    int guard = 0;
    while (frameElapsed >= frameDelay(module) && guard < 128) {
      frameElapsed -= frameDelay(module);
      if (animationMode == ComputerscareBlank::ANIMATION_RANDOM) {
        scriptFrame = (int)std::floor(random::uniform() * frameCount);
      } else {
        scriptFrame++;
      }
      mapCurrentFrame();
      guard++;
    }

    gifBuddy.displayGifFrame(vg, mappedFrame);
  }
};

template <class TBase>
struct tPNGDisplay : TBase {
  ComputerscareBlank* blankModule = nullptr;

  int imgWidth = 1;
  int imgHeight = 1;
  float imgRatio = 1.f;
  float widgetRatio = 1.f;
  int lastEnum = -1;
  std::string path = "empty";
  int img = 0;
  int currentFrame = -1;
  int displayedScriptFrame = 0;
  int displayedMappedFrame = 0;
  bool missingOrBroken = false;
  AnimatedGifBuddy gifBuddy;
  CustomBlankGifPlayback previousPlayback;
  float previousZoomX = 1.f;
  float previousZoomY = 1.f;
  float previousXOffset = 0.f;
  float previousYOffset = 0.f;
  bool hasPreviousImage = false;

  bool lightWidgetMode = false;

  tPNGDisplay() {}

  void resetZooms() {
    float displayWidth =
        this->box.size.x > 0.f ? this->box.size.x : blankModule->width;
    float displayHeight =
        this->box.size.y > 0.f ? this->box.size.y : blankModule->height;
    if (blankModule->imageFitEnum == 0) {
      blankModule->zoomX = displayWidth / imgWidth;
      blankModule->zoomY = displayHeight / imgHeight;
      blankModule->xOffset = 0;
      blankModule->yOffset = 0;

    } else if (blankModule->imageFitEnum == 1) {  // fit width
      blankModule->zoomX = displayWidth / imgWidth;
      blankModule->zoomY = blankModule->zoomX;
      blankModule->xOffset = 0;
      blankModule->yOffset = 0;

    } else if (blankModule->imageFitEnum == 2) {  // fit height
      blankModule->zoomY = displayHeight / imgHeight;
      blankModule->zoomX = blankModule->zoomY;
      blankModule->xOffset = 0;
      blankModule->yOffset = 0;
    } else if (blankModule->imageFitEnum == 3) {
    }
  }

  void setOffsets() {}
  void drawLayer(const BGPanel::DrawArgs& args, int layer) override {
    if (layer == 1 && lightWidgetMode) {
      drawImage(args);
    }
    Widget::drawLayer(args, layer);
  }
  void draw(const rack::Widget::DrawArgs& args) override {
    if (!lightWidgetMode) {
      drawImage(args);
    }
  }

  void drawImageHandle(const BGPanel::DrawArgs& args, int imageHandle,
                       int imageWidth, int imageHeight, float zoomX,
                       float zoomY, float xOffset, float yOffset, float alpha) {
    if (imageHandle <= 0 || imageWidth <= 0 || imageHeight <= 0 ||
        alpha <= 0.f) {
      return;
    }
    nvgSave(args.vg);
    nvgBeginPath(args.vg);
    nvgScale(args.vg, zoomX, zoomY);
    NVGpaint imgPaint = nvgImagePattern(args.vg, xOffset, yOffset, imageWidth,
                                        imageHeight, 0, imageHandle, alpha);
    nvgRect(args.vg, xOffset, yOffset, imageWidth, imageHeight);
    nvgFillPaint(args.vg, imgPaint);
    nvgFill(args.vg);
    nvgClosePath(args.vg);
    nvgRestore(args.vg);
  }

  void onContextDestroy(const widget::Widget::ContextDestroyEvent& e) override {
    img = gifBuddy.imageHandle = 0;
    previousPlayback.imageHandle = previousPlayback.gifBuddy.imageHandle = 0;
    TBase::onContextDestroy(e);
  }

  void drawImage(const BGPanel::DrawArgs& args) {
    if (blankModule && blankModule->loadedJSON) {
      std::string modulePath = blankModule->getPath();
      // Restore decoded frames without resetting playback, zoom or a crossfade.
      if (!img && gifBuddy.initialized)
        img = gifBuddy.restoreImage(args.vg, imgWidth, imgHeight,
                                    displayedMappedFrame);
      if (hasPreviousImage && !previousPlayback.imageHandle)
        previousPlayback.imageHandle = previousPlayback.gifBuddy.restoreImage(
            args.vg, previousPlayback.imageWidth, previousPlayback.imageHeight,
            previousPlayback.mappedFrame);
      if (path != modulePath) {
        if (blankModule->crossfadePending && img > 0 && imgWidth > 0 &&
            imgHeight > 0) {
          previousPlayback.capture(gifBuddy, img, imgWidth, imgHeight,
                                   displayedScriptFrame, displayedMappedFrame,
                                   blankModule);
          previousZoomX = blankModule->zoomX;
          previousZoomY = blankModule->zoomY;
          previousXOffset = blankModule->xOffset;
          previousYOffset = blankModule->yOffset;
          hasPreviousImage = true;
          blankModule->crossfadePending = false;
        } else {
          hasPreviousImage = false;
        }

        currentFrame = 0;
        INFO("Custom Blank loading image: %s", modulePath.c_str());
        gifBuddy = AnimatedGifBuddy(args.vg, modulePath.c_str());

        if (gifBuddy.getImageStatus() == 3) {
          std::string badGifPath =
              asset::plugin(pluginInstance, "res/img/broken-file.gif");
          INFO("Custom Blank loading fallback image: %s", badGifPath.c_str());
          gifBuddy = AnimatedGifBuddy(args.vg, badGifPath.c_str());
          missingOrBroken = true;
        } else {
          missingOrBroken = false;
        }
        img = gifBuddy.getHandle();
        if (img <= 0) {
          blankModule->setImageStatus(3);
          blankModule->setReady(false);
          path = modulePath;
          return;
        }
        int numImageFrames = gifBuddy.getFrameCount();

        blankModule->setFrameCount(numImageFrames);

        // if this check isnt performed, windows crashes with non-gifs due to
        // the call to vector insert
        if (numImageFrames > 1) {
          blankModule->setFrameCount(gifBuddy.getFrameCount());
          blankModule->setFrameDelays(gifBuddy.getAllFrameDelaysSeconds());
          blankModule->setTotalGifDuration(gifBuddy.getTotalGifDuration());
          blankModule->setTotalGifDurationIfInPingPongMode(
              gifBuddy.getPingPongGifDuration());
          blankModule->setFrameDelay(gifBuddy.getSecondsDelay(0));
        }

        int imageStatus = gifBuddy.getImageStatus();
        blankModule->setImageStatus(imageStatus);

        // couldnt load file
        blankModule->setContainingDirectory();
        blankModule->setReady(true);

        nvgImageSize(args.vg, img, &imgWidth, &imgHeight);
        if (imgWidth <= 0 || imgHeight <= 0) {
          blankModule->setImageStatus(3);
          blankModule->setReady(false);
          path = modulePath;
          return;
        }
        imgRatio = ((float)imgWidth / (float)imgHeight);

        /*
                1) user selects image from dialog: reset zooms
                2) change came from slideshow: reset zooms

                3) loaded from JSON dont reset zooms
        */

        if (blankModule->jsonFlag && !missingOrBroken) {
          // dont want to reset zooms if loading from json
          // unsure of another way to distinguish (1) from (3)
          // other than this janky flag
          blankModule->jsonFlag = false;
          blankModule->fitResetPending = false;
        } else {
          resetZooms();
          blankModule->jsonFlag = false;
        }

        path = modulePath;
      }

      if (blankModule->imageFitEnum != lastEnum && lastEnum != -1) {
        lastEnum = blankModule->imageFitEnum;
        resetZooms();
      }
      lastEnum = blankModule->imageFitEnum;
      if (blankModule->fitResetPending && blankModule->imageFitEnum != 3) {
        resetZooms();
        blankModule->fitResetPending = false;
      }
      if (!path.empty() && path != "empty") {
        float crossfadeAlpha = blankModule->getCrossfadeAlpha();
        if (hasPreviousImage && blankModule->crossfadeActive) {
          drawImageHandle(
              args, previousPlayback.imageHandle, previousPlayback.imageWidth,
              previousPlayback.imageHeight, previousZoomX, previousZoomY,
              previousXOffset, previousYOffset, 1.f - crossfadeAlpha);
          previousPlayback.advance(args.vg, blankModule,
                                   blankModule->crossfadeElapsed);
        } else if (!blankModule->crossfadeActive) {
          hasPreviousImage = false;
          previousPlayback.clear();
        }

        drawImageHandle(args, img, imgWidth, imgHeight, blankModule->zoomX,
                        blankModule->zoomY, blankModule->xOffset,
                        blankModule->yOffset, crossfadeAlpha);
      }
      if (!blankModule->pauseAnimation) {
        gifBuddy.displayGifFrame(args.vg, currentFrame);
        displayedScriptFrame = blankModule->currentFrame;
        displayedMappedFrame = currentFrame;
      }
    }
  }
  void step() override {
    if (blankModule && blankModule->loadedJSON) {
      if (blankModule->mappedFrame != currentFrame) {
        currentFrame = blankModule->mappedFrame;
      }
      if (blankModule->scrubbing) {
        currentFrame = blankModule->scrubFrame;
      }
    }
    TBase::step();
  }
};

typedef tPNGDisplay<TransparentWidget> PNGDisplayTransparentWidget;

struct PNGDisplay : Widget {
  int counter = 0;
  bool lightWidgetMode = false;
  PNGDisplay(ComputerscareBlank* blankModule) {
    module = blankModule;

    pngTransparent = new PNGDisplayTransparentWidget();
    pngTransparent->blankModule = blankModule;

    addChild(pngTransparent);
    Widget();
  }
  void resetZooms() {
    pngTransparent->box.size = box.size;
    pngTransparent->resetZooms();
  }
  void step() override {
    if (module) {
      pngTransparent->box.size = box.size;
      bool moduleLightWidgetMode = module->getLightWidgetMode();
      if (moduleLightWidgetMode != lightWidgetMode) {
        lightWidgetMode = moduleLightWidgetMode;
        pngTransparent->lightWidgetMode = lightWidgetMode;
      }
    }
    Widget::step();
  }
  PNGDisplayTransparentWidget* pngTransparent;
  ComputerscareBlank* module = nullptr;
};

struct GiantFrameDisplay : TransparentWidget {
  ComputerscareBlank* module = nullptr;
  SmallLetterDisplay* description = nullptr;
  SmallLetterDisplay* frameDisplay = nullptr;
  GiantFrameDisplay() {
    box.size = Vec(200, 380);

    description = new SmallLetterDisplay();
    description->value =
        "Frame Zero, for EOC output, reset input, and sync mode";
    description->fontSize = 24;
    description->breakRowWidth = 200.f;
    description->box.pos.y = box.size.y - 130;

    frameDisplay = new SmallLetterDisplay();
    frameDisplay->fontSize = 90;
    frameDisplay->box.size = Vec(300, 120);
    frameDisplay->textOffset = Vec(0, 50);
    frameDisplay->box.pos.y = box.size.y - 200;
    frameDisplay->breakRowWidth = 200.f;
    frameDisplay->baseColor = nvgRGBAf(0.8, 0.8, 0.8, 0.7);

    addChild(frameDisplay);
    addChild(description);

    TransparentWidget();
  }
  void step() {
    if (module) {
      visible = module->scrubbing;
      frameDisplay->value =
          string::f("%i / %i", module->scrubFrame + 1, module->numFrames);
    } else {
      visible = false;
    }
    TransparentWidget::step();
  }
  void draw(const DrawArgs& args) {
    if (module) {
      TransparentWidget::draw(args);
    }
  }
};

struct ComputerscareBlankWidget : ModuleWidget {
  ComputerscareBlankWidget(ComputerscareBlank* blankModule) {
    setModule(blankModule);
    this->blankModule = blankModule;
    if (blankModule) {
      box.size = Vec(blankModule->width, blankModule->height);
    } else {
      box.size = Vec(8 * 15, 380);
    }
    {
      BGPanel* bgPanel = new BGPanel(nvgRGB(0xE0, 0xE0, 0xD9));
      bgPanel->box.size = box.size;
      this->bgPanel = bgPanel;
      addChild(bgPanel);
      ComputerscareSVGPanel* panel = new ComputerscareSVGPanel();
      panel->box.size = box.size;
      panel->setBackground(APP->window->loadSvg(asset::plugin(
          pluginInstance, "res/panels/ComputerscareCustomBlankPanel.svg")));
      this->panel = panel;
      addChild(panel);
    }

    if (blankModule) {
      {
        PNGDisplay* pngDisplay = new PNGDisplay(blankModule);
        pngDisplay->box.pos = Vec(0, 0);

        pngDisplay->box.size = Vec(blankModule->width, blankModule->height);

        this->pngDisplay = pngDisplay;
        addChild(pngDisplay);
      }
    }
    ComputerscareResizeHandle* leftHandle = new ComputerscareResizeHandle();

    ComputerscareResizeHandle* rightHandle = new ComputerscareResizeHandle();
    rightHandle->right = true;
    this->leftHandle = leftHandle;
    this->rightHandle = rightHandle;
    addChild(leftHandle);
    addChild(rightHandle);

    frameDisplay = new GiantFrameDisplay();
    frameDisplay->module = blankModule;
    addChild(frameDisplay);
  }

  void drawLayer(const DrawArgs& args, int layer) override {
    if (blankModule && blankModule->hidePanel && layer == -1) return;
    ModuleWidget::drawLayer(args, layer);
  }

  void appendContextMenu(Menu* menu) override {
    ComputerscareBlank* blank =
        dynamic_cast<ComputerscareBlank*>(this->blankModule);
    if (!blank) return;

    menu->addChild(new MenuEntry);

    menu->addChild(createSubmenuItem("Image Scaling", "", [=](Menu* submenu) {
      submenu->addChild(construct<ImageFitModeItem>(
          &MenuItem::text, "Fit Both (stretch both directions)",
          &ImageFitModeItem::blank, blank, &ImageFitModeItem::imageFitEnum, 0));
      submenu->addChild(construct<ImageFitModeItem>(
          &MenuItem::text, "Fit Width", &ImageFitModeItem::blank, blank,
          &ImageFitModeItem::imageFitEnum, 1));
      submenu->addChild(construct<ImageFitModeItem>(
          &MenuItem::text, "Fit Height", &ImageFitModeItem::blank, blank,
          &ImageFitModeItem::imageFitEnum, 2));
      submenu->addChild(construct<ImageFitModeItem>(
          &MenuItem::text, "Free", &ImageFitModeItem::blank, blank,
          &ImageFitModeItem::imageFitEnum, 3));
    }));

    InvertedMenuToggle* dimVisualsWithRoom = new InvertedMenuToggle(
        blank->paramQuantities[ComputerscareBlank::LIGHT_WIDGET_MODE],
        "Dim Visuals with Room");
    menu->addChild(dimVisualsWithRoom);

    menu->addChild(createBoolPtrMenuItem("Hide panel", "", &blank->hidePanel));

    menu->addChild(construct<MenuLabel>(&MenuLabel::text, ""));
    LoadImageItem* loadImageItem =
        createMenuItem<LoadImageItem>("Load image (PNG, JPEG, BMP, GIF)");
    loadImageItem->blankModule = blank;
    menu->addChild(loadImageItem);

    menu->addChild(
        construct<MenuLabel>(&MenuLabel::text, "Current Image Path:"));
    menu->addChild(construct<MenuLabel>(&MenuLabel::text, blank->getPath()));

    menu->addChild(construct<MenuLabel>(&MenuLabel::text, ""));

    MenuToggle* animEnabled = new MenuToggle(
        blank->paramQuantities[ComputerscareBlank::ANIMATION_ENABLED]);
    menu->addChild(animEnabled);

    menu->addChild(
        createSubmenuItem("Animation Options", "", [=](Menu* submenu) {
          ParamSelectMenu* modeMenu = new ParamSelectMenu();
          modeMenu->text = "Animation Mode";
          modeMenu->rightText = RIGHT_ARROW;
          modeMenu->param =
              blank->paramQuantities[ComputerscareBlank::ANIMATION_MODE];
          modeMenu->options = blank->animationModeDescriptions;
          submenu->addChild(modeMenu);

          MenuToggle* constantDelay = new MenuToggle(
              blank->paramQuantities[ComputerscareBlank::CONSTANT_FRAME_DELAY]);
          submenu->addChild(constantDelay);

          MenuEntry* sliderSpacer = new MenuEntry;
          sliderSpacer->box.size.y = 8.f;
          submenu->addChild(sliderSpacer);

          submenu->addChild(new MenuParamSlider(
              blank->paramQuantities[ComputerscareBlank::ANIMATION_SPEED]));
        }));

    menu->addChild(new MenuEntry);

    MenuToggle* slideshowEnabled = new MenuToggle(
        blank->paramQuantities[ComputerscareBlank::SLIDESHOW_ACTIVE]);
    menu->addChild(slideshowEnabled);

    menu->addChild(
        createSubmenuItem("Slideshow Options", "", [=](Menu* submenu) {
          submenu->addChild(construct<MenuLabel>(
              &MenuLabel::text, "Slideshow / Next File Behavior"));
          for (unsigned int i = 0; i < blank->nextFileDescriptions.size();
               i++) {
            ssmi* menuItem = new ssmi(
                i,
                blank->paramQuantities[ComputerscareBlank::NEXT_FILE_BEHAVIOR]);
            menuItem->text = blank->nextFileDescriptions[i];
            submenu->addChild(menuItem);
          }

          submenu->addChild(new MenuParamSlider(
              blank->paramQuantities[ComputerscareBlank::SHUFFLE_SEED]));

          submenu->addChild(new MenuParamSlider(
              blank->paramQuantities[ComputerscareBlank::SLIDESHOW_TIME]));

          MenuEntry* sliderSpacer = new MenuEntry;
          sliderSpacer->box.size.y = 8.f;
          submenu->addChild(sliderSpacer);

          submenu->addChild(
              construct<MenuLabel>(&MenuLabel::text, "Crossfade"));

          MenuToggle* crossfadeEnabled = new MenuToggle(
              blank->paramQuantities[ComputerscareBlank::CROSSFADE_ENABLED]);
          submenu->addChild(crossfadeEnabled);

          MenuEntry* crossfadeSliderSpacer = new MenuEntry;
          crossfadeSliderSpacer->box.size.y = 8.f;
          submenu->addChild(crossfadeSliderSpacer);

          submenu->addChild(new MenuParamSlider(
              blank->paramQuantities[ComputerscareBlank::CROSSFADE_TIME]));
        }));

    menu->addChild(new MenuEntry);

    KeyboardControlChildMenu* kbMenu = new KeyboardControlChildMenu();
    kbMenu->text = "Keyboard Controls";
    kbMenu->rightText = RIGHT_ARROW;
    kbMenu->blank = blank;
    menu->addChild(kbMenu);
  }
  void step() override {
    if (module && blankModule) {
      if (blankModule && !blankModule->loadedJSON) {
        box.size.x = blankModule->width;
        panel->box.size.x = blankModule->width;
        bgPanel->box.size.x = blankModule->width;
        panel->box.pos.x = blankModule->width / 2 - 60.f;
        pngDisplay->box.size.x = blankModule->width;

        rightHandle->box.pos.x = blankModule->width - rightHandle->box.size.x;
        blankModule->loadedJSON = true;
        blankModule->jsonFlag = true;

      } else {
        if (box.size.x != blankModule->width) {
          blankModule->width = box.size.x;
          panel->box.pos.x = box.size.x / 2 - 60.f;
          pngDisplay->box.size.x = box.size.x;

          bgPanel->box.size.x = box.size.x;
          rightHandle->box.pos.x = box.size.x - rightHandle->box.size.x;
          pngDisplay->resetZooms();
        }
        bgPanel->visible = !blankModule->hidePanel;
        panel->visible =
            !blankModule->hidePanel && !blankModule->hasImagePath();
      }
      ModuleWidget::step();
    }
  };
  void onHoverKey(const event::HoverKey& e) override {
    if (!blankModule) {
      ModuleWidget::onHoverKey(e);
      return;
    }
    float dZoom = 0.05;
    float dPosition = 10.f;
    if (e.isConsumed()) return;

    // Scroll with arrow keys
    /*float arrowSpeed = 30.0;
    if ((e.mods & RACK_MOD_MASK) == (RACK_MOD_CTRL | GLFW_MOD_SHIFT))
            arrowSpeed /= 16.0;
    else if ((e.mods & RACK_MOD_MASK) == RACK_MOD_CTRL)
            arrowSpeed *= 4.0;
    else if ((e.mods & RACK_MOD_MASK) == GLFW_MOD_SHIFT)
            arrowSpeed /= 4.0;*/
    // duplicate is ctrl-d, ignore keys if mods are pressed so duplication
    // doesnt translate the image
    if (e.action == RACK_HELD && !e.mods) {
      if (e.keyName == "a") {
        blankModule->xOffset += dPosition / blankModule->zoomX;
        e.consume(this);
      } else if (e.keyName == "s") {
        blankModule->yOffset -=
            (blankModule->invertY ? dPosition : -dPosition) /
            blankModule->zoomY;
        e.consume(this);
      } else if (e.keyName == "d") {
        blankModule->xOffset -= dPosition / blankModule->zoomX;
        e.consume(this);
      } else if (e.keyName == "w") {
        blankModule->yOffset +=
            (blankModule->invertY ? dPosition : -dPosition) /
            blankModule->zoomY;
        e.consume(this);
      } else if (e.keyName == "z") {
        blankModule->zoomX *= (1 + dZoom);
        blankModule->zoomY *= (1 + dZoom);
        e.consume(this);
      } else if (e.keyName == "x") {
        blankModule->zoomX *= (1 - dZoom);
        blankModule->zoomY *= (1 - dZoom);
        e.consume(this);
      } else if (e.keyName == "q") {
        blankModule->rotation += 1;
        blankModule->rotation %= 4;
        e.consume(this);
      } else if (e.keyName == "e") {
        blankModule->rotation -= 1;
        blankModule->rotation += 4;
        blankModule->rotation %= 4;
        e.consume(this);
      } else if (e.keyName == "j") {
        blankModule->prevFrame();
        e.consume(this);
      } else if (e.keyName == "l") {
        blankModule->nextFrame();
        e.consume(this);
      }
    }
    if (e.action == GLFW_RELEASE) {
      if (e.keyName == "k") {
        blankModule->goToFrame(0);
        e.consume(this);
      } else if (e.keyName == "i") {
        blankModule->goToRandomFrame();
        e.consume(this);
      } else if (e.keyName == "u") {
        blankModule->goToRandomFrame();
        e.consume(this);
      } else if (e.keyName == "p") {
        blankModule->toggleAnimationEnabled();
        e.consume(this);
      } else if (e.keyName == "m") {
        blankModule->toggleSlideshowEnabled();
        e.consume(this);
      } else if (e.keyName == "o") {
        blankModule->loadRandomGif();
        e.consume(this);
      } else if (e.keyName == "[") {
        blankModule->prevFileInCatalog();
        e.consume(this);
      } else if (e.keyName == "]") {
        blankModule->nextFileInCatalog();
        e.consume(this);
      }
    }
    ModuleWidget::onHoverKey(e);
  }

  void onPathDrop(const PathDropEvent& e) override {
    if (!blankModule) return;
    for (const std::string& path : e.paths) {
      if (!computerscareIsSupportedImagePath(path)) continue;

      blankModule->setPath(path);
      blankModule->jsonFlag = false;
      if (pngDisplay) {
        pngDisplay->pngTransparent->path = "empty";
      }
      e.consume(this);
      return;
    }
    ModuleWidget::onPathDrop(e);
  }

  ComputerscareBlank* blankModule = nullptr;
  PNGDisplay* pngDisplay = nullptr;
  ComputerscareSVGPanel* panel = nullptr;
  BGPanel* bgPanel = nullptr;
  TransparentWidget* display = nullptr;
  ComputerscareResizeHandle* leftHandle = nullptr;
  ComputerscareResizeHandle* rightHandle = nullptr;
  GiantFrameDisplay* frameDisplay = nullptr;
};

Model* modelComputerscareBlank =
    createModel<ComputerscareBlank, ComputerscareBlankWidget>(
        "computerscare-blank");
