#pragma once
#include <app/CableWidget.hpp>
#include <stb_image_write.h>

#include <algorithm>
#include <app/Scene.hpp>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <thread>
#include <chrono>
#include <engine/Engine.hpp>
#include <history.hpp>
#include <memory>
#include <patch.hpp>
#include <random.hpp>
#include <settings.hpp>
#include <system.hpp>
#include <ui/common.hpp>

namespace rack { namespace window { bool previewHeadless(); void previewPollEvents(); } }

using namespace rack;

inline void initializeRack(const char* assets, const char* output) {
  asset::systemDir = assets;
  asset::userDir = std::string(output) + "/runtime";
  system::createDirectories(asset::userDir);
  // Scene autosaves settings during long integration runs.
  settings::settingsPath = asset::user("settings.json");
  settings::devMode = true;
  system::init();
  random::init();
  string::init();
  ui::init();
  if (!window::previewHeadless()) window::init();
  std::fprintf(stderr, "Preview: initializing %s renderer\n",
               window::previewHeadless() ? "offscreen CGL" : "hidden GLFW");
}

inline void openRackWindow(Context& context) {
  contextSet(&context);
  context.engine = new engine::Engine;
  context.engine->setSampleRate(48000.f);
  context.event = new widget::EventState;
  context.history = new history::State;
  context.patch = new patch::Manager;
  context.patch->autosavePath = asset::user("preview-patch");
  context.window = new window::Window;
  if (context.window->win) glfwHideWindow(context.window->win);
  std::fprintf(stderr, "Preview: OpenGL renderer: %s\n", glGetString(GL_RENDERER));
  settings::showTipsOnLaunch = false;
  context.scene = new app::Scene;
}

struct PreviewContainer : widget::Widget {
  void draw(const DrawArgs& args) override {
    Widget::draw(args);
    Widget::drawLayer(args, 1);
  }
};

void capture(widget::Widget* widget, const std::string& path, float scale,
             bool advance = true,
             void (*benchmark)(widget::Widget*, widget::FramebufferWidget*, float) = nullptr) {
  // Step while unattached so the Rack-only keyboard overlay isn't installed.
  if (advance) widget->step();
  auto framebuffer =
      std::unique_ptr<widget::FramebufferWidget>(new widget::FramebufferWidget);
  framebuffer->oversample = 2.f;
  auto* container = new PreviewContainer;
  framebuffer->addChild(container);
  container->box.size = widget->box.size;
  framebuffer->box.size = widget->box.size;
  container->addChild(widget);
  framebuffer->render(math::Vec(scale, scale));
  if (benchmark) benchmark(widget, framebuffer.get(), scale);

  if (!framebuffer->getFramebuffer())
    throw std::runtime_error("Could not render framebuffer");
  nvgluBindFramebuffer(framebuffer->getFramebuffer());
  int width = 0, height = 0;
  nvgImageSize(APP->window->vg, framebuffer->getImageHandle(), &width, &height);
  std::vector<unsigned char> pixels(width * height * 4);
  glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
  for (int y = 0; y < height / 2; ++y)
    for (int x = 0; x < width * 4; ++x)
      std::swap(pixels[y * width * 4 + x],
                pixels[(height - 1 - y) * width * 4 + x]);
  if (!stbi_write_png(path.c_str(), width, height, 4, pixels.data(), width * 4))
    throw std::runtime_error("Could not write " + path);
  nvgluBindFramebuffer(nullptr);
  container->removeChild(widget);
  std::printf("%s (%d x %d)\n", path.c_str(), width, height);
}

// Offscreen groups own their plugs instead of attaching them to the live Rack.
struct GroupCableWidget : app::CableWidget {
  void onAdd(const AddEvent& e) override { widget::Widget::onAdd(e); }
  void onRemove(const RemoveEvent& e) override { widget::Widget::onRemove(e); }
};
