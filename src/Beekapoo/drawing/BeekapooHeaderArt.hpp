#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <rack.hpp>

namespace beekapoo {
namespace drawing {
inline void drawHeaderArt(const rack::widget::Widget::DrawArgs& args,
                          rack::widget::SvgWidget& svg, rack::math::Rect target,
                          bool title, rack::math::Rect titleInk, uint64_t seed,
                          bool stacked) {
  using rack::math::Rect;
  using rack::math::Vec;
  if (!svg.svg || target.size.x <= 0 || target.size.y <= 0) return;
  Rect ink = title ? titleInk : Rect(Vec(), svg.box.size);
  // Size every logo from its visible artwork, not transparent SVG
  // margins.
  if (!title && svg.svg->handle->shapes) {
    Vec minimum(INFINITY, INFINITY), maximum(-INFINITY, -INFINITY);
    for (auto* shape = svg.svg->handle->shapes; shape; shape = shape->next) {
      minimum.x = std::min(minimum.x, shape->bounds[0]);
      minimum.y = std::min(minimum.y, shape->bounds[1]);
      maximum.x = std::max(maximum.x, shape->bounds[2]);
      maximum.y = std::max(maximum.y, shape->bounds[3]);
    }
    ink = Rect(minimum, maximum - minimum);
  }
  float scale =
      std::min(target.size.x / ink.size.x, target.size.y / ink.size.y);
  nvgSave(args.vg);
  if (title) {
    nvgTranslate(args.vg, target.getCenter().x - ink.size.x * scale * .5f,
                 target.getCenter().y - ink.size.y * scale * .5f);
    nvgScale(args.vg, scale, scale);
  } else {
    float tilt = (int(seed & 31) - 15) * .002f;
    float shear = (int((seed >> 5) & 31) - 15) * .003f;
    float sx = scale * .82f;
    float sy = std::min(target.size.y / ink.size.y * .83f,
                        sx * (1.12f + ((seed >> 10) & 15) * .01f));
    // Center stacked artwork; otherwise right-align the visible ink.
    // Include the hash distortion when fitting it inside the margin.
    float hx = ink.size.x * sx * .5f, hy = ink.size.y * sy * .5f;
    float extentX = std::abs(std::cos(tilt)) * hx +
                    std::abs(std::cos(tilt) * shear - std::sin(tilt)) * hy;
    float extentY = std::abs(std::sin(tilt)) * hx +
                    std::abs(std::sin(tilt) * shear + std::cos(tilt)) * hy;
    float fit = std::min(1.f, std::min(target.size.x / (2 * extentX),
                                       target.size.y / (2 * extentY)));
    sx *= fit;
    sy *= fit;
    nvgTranslate(
        args.vg,
        stacked ? target.getCenter().x : target.getRight() - extentX * fit,
        target.getCenter().y);
    // Side-by-side artwork shares the title's visible top and bottom edges.
    // Apply this after measuring the tilted/sheared logo so its hash cannot
    // change the header alignment. Stacked artwork keeps its own proportions.
    if (!stacked)
      nvgScale(args.vg, 1, (target.size.y - 2) / (2 * extentY * fit));
    nvgRotate(args.vg, tilt);
    nvgTransform(args.vg, 1, 0, shear, 1, 0, 0);
    nvgScale(args.vg, sx, sy);
    nvgTranslate(args.vg, -ink.size.x * .5f, -ink.size.y * .5f);
  }
  nvgTranslate(args.vg, -ink.pos.x, -ink.pos.y);
  svg.draw(args);
  nvgRestore(args.vg);
}
}  // namespace drawing
}  // namespace beekapoo
