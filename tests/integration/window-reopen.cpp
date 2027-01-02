// Reproduce a DAW editor close/reopen without a DAW, patch or audio device.
#include <stb_image_write.h>

#include <patch.hpp>
#include <plugin/callbacks.hpp>

#include "Portaloof/PortaloofWidget.hpp"
#define modelComputerscareBlank modelBlankPreview
#include "ComputerscareBlank.cpp"
#undef modelComputerscareBlank

using namespace rack;

static void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

struct Layers : widget::Widget {
  void draw(const DrawArgs& args) override {
    Widget::draw(args);
    Widget::drawLayer(args, 1);
  }
};

static widget::FramebufferWidget* attach(widget::Widget* child) {
  auto* fb = new widget::FramebufferWidget;
  fb->box.size = child->box.size;
  auto* layers = new Layers;
  layers->box.size = child->box.size;
  layers->addChild(child);
  fb->addChild(layers);
  // Destroy test panels before the rack their ports reference.
  APP->scene->addChildBottom(fb);
  return fb;
}

static void savePreview(widget::FramebufferWidget* fb, std::string path) {
  int w = 0, h = 0;
  nvgImageSize(APP->window->vg, fb->getImageHandle(), &w, &h);
  check(w > 0 && h > 0, "Missing preview");
  std::vector<unsigned char> pixels(w * h * 4);
  nvgluBindFramebuffer(fb->getFramebuffer());
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
  nvgluBindFramebuffer(nullptr);
  for (int y = 0; y < h / 2; ++y)
    for (int x = 0; x < w * 4; ++x)
      std::swap(pixels[y * w * 4 + x], pixels[(h - 1 - y) * w * 4 + x]);
  check(stbi_write_png(path.c_str(), w, h, 4, pixels.data(), w * 4),
        "PNG write failed");
}

static void run(Context& context, plugin::Plugin& plugin,
                const std::string& output) {
  std::vector<widget::FramebufferWidget*> previews;
  std::vector<widget::FramebufferWidget*> live;
  ComputerscareBlankWidget* blankWidget = nullptr;
  ComputerscarePortaloofWidget* portal = nullptr;
  widget::FramebufferWidget* portalPreview = nullptr;
  for (auto* model : plugin.models) {
    auto* w = model->createModuleWidget(nullptr);
    previews.push_back(attach(w));
    auto* m = model->createModule();
    APP->engine->addModule(m);
    auto* panel = model->createModuleWidget(m);
    if (model == modelComputerscareOhPeas) {
      auto* state = json_pack("{s:b}", "mixMode", 1);
      m->dataFromJson(state);
      json_decref(state);
      m->outputs[2].channels = 1;
    }
    if (model == modelComputerscareBlank) {
      blankWidget = dynamic_cast<ComputerscareBlankWidget*>(panel);
      check(blankWidget, "Missing Blank widget");
      blankWidget->blankModule->setPath(
          asset::plugin(&plugin, "res/img/broken-file.gif"));
    }
    panel->step();
    live.push_back(attach(panel));
    if (model == modelComputerscarePortaloof) {
      portal = dynamic_cast<ComputerscarePortaloofWidget*>(w);
      portalPreview = previews.back();
    }
  }
  check(portal, "No Portaloof browser widget");
  check(blankWidget, "No Custom Blank");
  auto* display = blankWidget->pngDisplay->pngTransparent;
  auto* blank = blankWidget->blankModule;
  // Give the module-capture path an actual Rack member to render.
  auto* target = modelComputerscareKnolyPobs->createModule();
  context.engine->addModule(target);
  context.scene->rack->addModule(
      modelComputerscareKnolyPobs->createModuleWidget(target));
  auto* backdrop = new PortaloofBackdropWidget;
  backdrop->box.size = Vec(300, 380);
  auto* background = attach(backdrop);
  // Make the effect non-neutral regardless of the random preview settings.
  portal->browserModule = new ComputerscarePortaloof;
  auto* source = portal->browserModule;
  source->clearSource(0);
  source->setSourceImage(
      1, asset::plugin(&plugin, "doc/images/computerscare-face-logo.png"));
  source->inputSourceMix = 1.f;
  source->params[ComputerscarePortaloof::INPUT_SOURCE_MIX].setValue(1.f);
  source->sourceRowEnabled[1][ROW_HUE] = true;
  source->sourceRowValue[1][ROW_HUE] = 120.f;
  backdrop->module = source;
  for (int pass = 0; pass < 4; ++pass) {
    if (pass) {
      delete context.window;
      context.window = nullptr;
      // Check before drawing so a regression fails before unsafe GL calls.
      check(!portal->colorFBOs[1].initialized && !portal->loadedTexId[1] &&
                !portal->hasValidCache && !backdrop->hasValidCache &&
                !portal->rackSources[0].cacheEntry.hasFront &&
                !portal->rectSources[0].cacheEntry.hasFront &&
                !backdrop->loadedTexId[1] && !display->img &&
                !display->previousPlayback.imageHandle,
            "Stale graphics after window close");
      context.window = new window::Window;
    }
    source->sourceRowEnabled[1][ROW_KALEIDO] = true;
    source->sourceRowValue[1][ROW_KALEIDO] = pass % 2 ? 3.f : -3.f;
    source->freezeMode = pass >= 2;
    for (auto* fb : previews) {
      fb->render(Vec(1, 1));
      check(fb->getFramebuffer(), "Browser render failed");
    }
    auto& effect = portal->colorFBOs[1];
    check(effect.initialized && glIsProgram(effect.program) &&
              glIsBuffer(effect.vbo) && glIsTexture(effect.outTex) &&
              glIsTexture(portal->loadedTexId[1]),
          "Portaloof did not restore its GL resources");
    auto& capture = portal->rackSources[0];
    capture.setModule(target->id);
    auto captured = capture.render(context.window->vg);
    check(glIsTexture(captured.texId), "Missing captured module");
    // A recursive capture must read the last completed frame.
    capture.cacheEntry.rendering = true;
    check(capture.render(context.window->vg).texId == captured.texId,
          "Feedback no longer uses the last completed capture");
    capture.cacheEntry.rendering = false;
    auto crop = portal->rectSources[0].render(
        context.window->vg, portal->screenCap.nvgImg, Rect(0, 0, 60, 60));
    check(glIsTexture(crop.texId), "Missing captured rectangle");
    background->render(Vec(1, 1));
    check(backdrop->hasValidCache && glIsTexture(backdrop->loadedTexId[1]),
          "Backdrop did not reload its source");
    if (source->freezeMode)
      check(portal->frozenSourceValid[1] && backdrop->frozenSourceValid[1],
            "Freeze did not recapture after reopen");
    for (auto* fb : live) {
      fb->render(Vec(1, 1));
      check(fb->getFramebuffer(), "Live panel render failed");
    }
    int w = 0, h = 0;
    nvgImageSize(context.window->vg, display->img, &w, &h);
    check(w > 0 && h > 0 && w == display->imgWidth && h == display->imgHeight,
          "Blank image did not survive reopen");
    if (!pass) {
      blank->setPath(
          asset::plugin(&plugin, "doc/images/computerscare-face-logo.png"), 0,
          true);
      for (auto* fb : live) fb->render(Vec(1, 1));
      blank->zoomX = 1.25f;
    }
    check(display->hasPreviousImage && display->previousPlayback.isValid() &&
              blank->zoomX == 1.25f,
          "Blank lost its crossfade or zoom");
    int previousWidth = 0, previousHeight = 0;
    const auto& previous = display->previousPlayback;
    nvgImageSize(context.window->vg, previous.imageHandle, &previousWidth,
                 &previousHeight);
    check(previousWidth == previous.imageWidth &&
              previousHeight == previous.imageHeight,
          "Missing GIF during crossfade");
    glFinish();
    std::printf(
        "Window %d: %zu previews, live panels, backdrop, freeze and crossfade "
        "passed\n",
        pass + 1, previews.size());
  }
  savePreview(portalPreview, output + "/portaloof-reopened.png");
  backdrop->module = nullptr;
  context.scene->rack->clear();
}

int main(int argc, char** argv) {
  if (argc < 4) return 2;
  try {
    asset::systemDir = argv[2];
    asset::userDir = std::string(argv[3]) + "/runtime";
    system::createDirectories(asset::userDir);
    settings::devMode = true;
    settings::showTipsOnLaunch = false;
    system::init();
    random::init();
    string::init();
    ui::init();
    window::init();
    plugin::Plugin plugin;
    plugin.path = argv[1];
    plugin.slug = "computerscare";
    Context context;
    contextSet(&context);
    context.engine = new engine::Engine;
    context.engine->setSampleRate(48000);
    context.event = new widget::EventState;
    context.history = new history::State;
    context.patch = new patch::Manager;
    context.patch->autosavePath = asset::user("preview-patch");
    context.window = new window::Window;
    context.scene = new app::Scene;
    init(&plugin);
    run(context, plugin, argv[3]);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "Window reopen failed: %s\n", e.what());
    return 1;
  }
}
