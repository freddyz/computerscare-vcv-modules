#pragma once
#include <functional>
#include <memory>

#include "ShortcutKeys.hpp"

namespace computerscare {
namespace shortcuts {
inline bool textEditing() {
  if (!APP || !APP->event) return false;
  for (auto* w = APP->event->getSelectedWidget(); w; w = w->parent)
    if (dynamic_cast<rack::ui::TextField*>(w)) return true;
  return false;
}
inline bool held(bool typing = false) {
  if (!APP || !APP->window || !APP->window->win ||
      !glfwGetWindowAttrib(APP->window->win, GLFW_FOCUSED))
    return false;
  int mods = APP->window->getMods();
  for (int key : {GLFW_KEY_GRAVE_ACCENT, GLFW_KEY_F2})
    if (helpKey(key, mods, typing) &&
        glfwGetKey(APP->window->win, key) == GLFW_PRESS)
      return true;
  return false;
}
inline bool active(rack::widget::Widget* owner) {
  if (!APP || !APP->event) return false;
  for (auto* target :
       {APP->event->getHoveredWidget(), APP->event->getSelectedWidget(),
        APP->event->getDraggedWidget()})
    for (auto* w = target; w; w = w->parent)
      if (w == owner) return true;
  return false;
}
// Rack's cable layer is 3; a final sibling draws hints above plugs and cables.
struct Overlay : rack::widget::TransparentWidget {
  std::weak_ptr<std::function<void(const DrawArgs&)>> paint;
  void step() override {
    if (paint.expired()) requestDelete();
    rack::widget::TransparentWidget::step();
  }
  void drawLayer(const DrawArgs& args, int layer) override {
    if (layer == 3)
      if (auto draw = paint.lock()) (*draw)(args);
  }
};
struct Entry {
  std::string key, description;
  Entry(std::string key, std::string description)
      : key(std::move(key)), description(std::move(description)) {}
};
inline std::string bracket(const std::string& key) {
  return key.empty() || key.front() == '[' ? key : "[" + key + "]";
}
inline void plaque(NVGcontext* vg, rack::math::Rect r, bool accent) {
  nvgBeginPath(vg);
  nvgMoveTo(vg, r.pos.x, r.pos.y + 1);
  nvgLineTo(vg, r.getRight() - 1, r.pos.y);
  nvgLineTo(vg, r.getRight(), r.getBottom() - 1);
  nvgLineTo(vg, r.pos.x + 1, r.getBottom());
  nvgClosePath(vg);
  nvgFillColor(vg,
               accent ? nvgRGBA(236, 223, 139, 245) : nvgRGBA(31, 34, 34, 245));
  nvgFill(vg);
  nvgStrokeColor(vg, nvgRGBA(6, 8, 8, 235));
  nvgStrokeWidth(vg, .7f);
  nvgStroke(vg);
}
inline void badge(const rack::widget::Widget::DrawArgs& args,
                  rack::widget::Widget* owner, rack::widget::Widget* control,
                  const std::string& key,
                  std::vector<rack::math::Rect>* occupied = nullptr) {
  if (!control || !control->visible) return;
  auto font =
      APP->window->loadFont(rack::asset::system("res/fonts/DejaVuSans.ttf"));
  if (!font) return;
  auto* vg = args.vg;
  nvgSave(vg);
  nvgFontFaceId(vg, font->handle);
  nvgFontSize(vg, 8.f);
  auto text = bracket(key);
  float width = nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, nullptr) + 5;
  auto corner = control->getRelativeOffset(
      rack::math::Vec(control->box.size.x, 0), owner);
  rack::math::Rect r(corner + rack::math::Vec(1 - width, -9),
                     rack::math::Vec(width, 13));
  auto original = r;
  if (occupied) {
    bool collision;
    do {
      collision = false;
      for (const auto& previous : *occupied) {
        if (r.pos.x < previous.getRight() + 2 &&
            r.getRight() + 2 > previous.pos.x &&
            r.pos.y < previous.getBottom() + 2 &&
            r.getBottom() + 2 > previous.pos.y) {
          r.pos.y = previous.pos.y - r.size.y - 2;
          collision = true;
          break;
        }
      }
    } while (collision);
    occupied->push_back(r);
  }
  if (r.pos.y != original.pos.y) {
    nvgBeginPath(vg);
    nvgMoveTo(vg, r.getRight() - 3, r.getBottom());
    nvgLineTo(vg, corner.x - 2, corner.y);
    nvgStrokeColor(vg, nvgRGB(236, 223, 139));
    nvgStrokeWidth(vg, .8f);
    nvgStroke(vg);
  }
  plaque(vg, r, true);
  nvgFillColor(vg, nvgRGB(24, 26, 25));
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  auto center = r.getCenter();
  nvgText(vg, center.x, center.y, text.c_str(), nullptr);
  nvgRestore(vg);
}
// Draw in owner's coordinates. Measure both columns; scale only when the
// complete guide cannot fit the viewport, never truncate shortcut descriptions.
inline rack::math::Vec guideSize(NVGcontext* vg, const std::string& moduleName,
                                 const std::vector<Entry>& entries) {
  nvgFontSize(vg, 12);
  float keys = 0, descriptions = 0;
  for (const auto& e : entries) {
    auto key = bracket(e.key);
    keys =
        std::max(keys, nvgTextBounds(vg, 0, 0, key.c_str(), nullptr, nullptr));
    descriptions = std::max(
        descriptions,
        nvgTextBounds(vg, 0, 0, e.description.c_str(), nullptr, nullptr));
  }
  auto hover = "Hold [~] or [F2] while hovered over " + moduleName + ".";
  float instruction = nvgTextBounds(vg, 0, 0, hover.c_str(), nullptr, nullptr);
  nvgFontSize(vg, 14);
  float heading =
      nvgTextBounds(vg, 0, 0, "Keyboard Shortcuts", nullptr, nullptr);
  return rack::math::Vec(
      std::max(270.f, std::max(std::max(heading, instruction) + 24,
                               keys + descriptions + 38)),
      62 + entries.size() * 18);
}
inline void guide(const rack::widget::Widget::DrawArgs& args,
                  rack::widget::Widget* owner, const std::string& moduleName,
                  const std::vector<Entry>& entries, bool fitViewport = true,
                  rack::math::Vec position = rack::math::Vec(NAN, NAN)) {
  auto font =
      APP->window->loadFont(rack::asset::system("res/fonts/DejaVuSans.ttf"));
  if (!font) return;
  auto* vg = args.vg;
  nvgSave(vg);
  nvgResetScissor(vg);
  nvgFontFaceId(vg, font->handle);
  auto size = guideSize(vg, moduleName, entries);
  if (!position.isFinite())
    position = rack::math::Vec(owner->box.size.x + 9, 5);
  float scale = 1;
  if (fitViewport && APP->scene) {
    float zoom = std::max(.1f, owner->getAbsoluteZoom());
    auto origin = owner->getAbsoluteOffset(rack::math::Vec()) / zoom;
    auto available = APP->scene->box.size / zoom;
    scale = std::min(
        1.f, std::min((available.x - 8) / size.x, (available.y - 8) / size.y));
    scale = std::max(.1f, scale);
    auto drawn = size * scale;
    if (origin.x + position.x + drawn.x > available.x - 4)
      position.x = -drawn.x - 9;
    position.x = rack::clamp(
        position.x, 4 - origin.x,
        std::max(4 - origin.x, available.x - drawn.x - origin.x - 4));
    position.y = rack::clamp(
        position.y, 4 - origin.y,
        std::max(4 - origin.y, available.y - drawn.y - origin.y - 4));
  }
  nvgTranslate(vg, position.x, position.y);
  nvgScale(vg, scale, scale);
  plaque(vg, rack::math::Rect(rack::math::Vec(), size), false);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
  nvgFontSize(vg, 14);
  nvgFillColor(vg, nvgRGB(236, 223, 139));
  nvgText(vg, 12, 10, "Keyboard Shortcuts", nullptr);
  nvgFontSize(vg, 12);
  float x = 12;
  for (const auto& part :
       std::vector<Entry>{{"", "Hold "}, {"~", ""}, {"", " or "}, {"F2", ""}}) {
    std::string text = part.key.empty() ? part.description : bracket(part.key);
    nvgFillColor(
        vg, part.key.empty() ? nvgRGB(235, 238, 237) : nvgRGB(236, 223, 139));
    nvgText(vg, x, 32, text.c_str(), nullptr);
    x += nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, nullptr);
  }
  nvgFillColor(vg, nvgRGB(235, 238, 237));
  auto hover = " while hovered over " + moduleName + ".";
  nvgText(vg, x, 32, hover.c_str(), nullptr);
  float keyWidth = 0;
  for (const auto& e : entries) {
    auto key = bracket(e.key);
    keyWidth = std::max(keyWidth,
                        nvgTextBounds(vg, 0, 0, key.c_str(), nullptr, nullptr));
  }
  float y = 56;
  for (const auto& e : entries) {
    auto key = bracket(e.key);
    nvgFillColor(vg, nvgRGB(236, 223, 139));
    nvgText(vg, 12, y, key.c_str(), nullptr);
    nvgFillColor(vg, nvgRGB(235, 238, 237));
    float descriptionX = 26 + keyWidth;
    const auto* text = e.description.c_str();
    nvgText(vg, descriptionX, y, text, nullptr);
    auto match = descriptionLetter(e.key, e.description);
    if (match != std::string::npos) {
      // Overlay one glyph at its original position to preserve text kerning.
      std::vector<NVGglyphPosition> glyphs(e.description.size());
      int count = nvgTextGlyphPositions(vg, descriptionX, y, text, nullptr,
                                        glyphs.data(), int(glyphs.size()));
      for (int i = 0; i < count; ++i) {
        if (glyphs[i].str != text + match) continue;
        nvgFillColor(vg, nvgRGB(236, 223, 139));
        nvgText(vg, glyphs[i].x, y, text + match, text + match + 1);
        break;
      }
    }
    y += 18;
  }
  nvgRestore(vg);
}
}  // namespace shortcuts
}  // namespace computerscare
