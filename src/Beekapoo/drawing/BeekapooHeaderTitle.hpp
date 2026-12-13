#pragma once
#include <algorithm>
#include <rack.hpp>
#include <string>
#include <vector>

#include "../../ComputerscareDisplayBounds.hpp"

namespace beekapoo {
namespace drawing {
struct HeaderTitleLine {
  size_t start, end;
  float y;
};
struct HeaderTitleLayout {
  float fontSize = 1;
  rack::math::Rect ink;
  std::vector<HeaderTitleLine> lines;
};
inline float fitHeaderTitle(NVGcontext* vg, const std::string& name,
                            rack::math::Vec size) {
  nvgTextLetterSpacing(vg, 0);
  nvgTextLineHeight(vg, 1);
  float width = std::max(1.f, size.x - 2), widestWord = 1;
  for (int halfPoints = 48; halfPoints >= 2; --halfPoints) {
    float fontSize = halfPoints * .5f;
    nvgFontSize(vg, fontSize);
    widestWord = 1;
    for (size_t start = name.find_first_not_of(" \t\r\n");
         start != std::string::npos;) {
      size_t end = name.find_first_of(" \t\r\n", start);
      if (end == std::string::npos) end = name.size();
      widestWord =
          std::max(widestWord, nvgTextBounds(vg, 0, 0, name.c_str() + start,
                                             name.c_str() + end, nullptr));
      start = name.find_first_not_of(" \t\r\n", end);
    }
    float bounds[4];
    nvgTextBoxBounds(vg, 0, 0, width, name.c_str(), nullptr, bounds);
    if (widestWord <= width && bounds[3] - bounds[1] <= size.y - 2)
      return fontSize;
  }
  return std::min(1.f, width / widestWord);
}
inline HeaderTitleLayout layoutHeaderTitle(NVGcontext* vg,
                                           const std::string& name,
                                           rack::math::Vec size) {
  HeaderTitleLayout layout;
  layout.fontSize = fitHeaderTitle(vg, name, size);
  nvgFontSize(vg, layout.fontSize);
  float lineHeight = 0, ascender = 0;
  nvgTextMetrics(vg, &ascender, nullptr, &lineHeight);
  const char* begin = name.c_str();
  const char* cursor = begin;
  NVGtextRow rows[8];
  float y = 0;
  rack::math::Vec minimum(INFINITY, INFINITY), maximum(-INFINITY, -INFINITY);
  int count;
  while ((count = nvgTextBreakLines(vg, cursor, nullptr,
                                    std::max(1.f, size.x - 2), rows, 8)) > 0) {
    count = std::min(count, 8);
    for (int i = 0; i < count; ++i) {
      float bounds[4];
      nvgTextBounds(vg, 0, y, rows[i].start, rows[i].end, bounds);
      // NanoVG returns line spacing vertically, including empty space above
      // and below the letters. Fit the actual Display font outlines instead.
      float top = INFINITY, bottom = -INFINITY;
      for (const char* p = rows[i].start; p < rows[i].end;) {
        uint32_t cp = static_cast<unsigned char>(*p++);
        int continuation = cp < 0x80 ? 0 : cp < 0xe0 ? 1 : cp < 0xf0 ? 2 : 3;
        if (continuation) cp &= (1u << (6 - continuation)) - 1;
        for (int n = 0; n < continuation && p < rows[i].end; ++n)
          cp = (cp << 6) | (static_cast<unsigned char>(*p++) & 0x3f);
        if (cp == ' ' || cp == '\t' || cp == 0xa0) continue;
        const auto& glyphs = computerscare::type::displayGlyphBounds;
        auto* glyph = std::lower_bound(
            std::begin(glyphs), std::end(glyphs), cp,
            [](const computerscare::type::DisplayGlyphBounds& a, uint32_t b) {
              return a.codepoint < b;
            });
        float units = layout.fontSize / computerscare::type::displayFontHeight;
        bool known = glyph != std::end(glyphs) && glyph->codepoint == cp;
        top = std::min(top,
                       known ? y + ascender - glyph->top * units : bounds[1]);
        bottom = std::max(
            bottom, known ? y + ascender - glyph->bottom * units : bounds[3]);
      }
      if (top <= bottom) {
        bounds[1] = top;
        bounds[3] = bottom;
      }
      minimum.x = std::min(minimum.x, bounds[0]);
      minimum.y = std::min(minimum.y, bounds[1]);
      maximum.x = std::max(maximum.x, bounds[2]);
      maximum.y = std::max(maximum.y, bounds[3]);
      layout.lines.push_back(
          {size_t(rows[i].start - begin), size_t(rows[i].end - begin), y});
      y += lineHeight;
    }
    cursor = rows[count - 1].next;
  }
  if (!layout.lines.empty())
    layout.ink = rack::math::Rect(minimum, maximum - minimum);
  return layout;
}
inline void drawHeaderTitle(NVGcontext* vg, const std::string& name,
                            const HeaderTitleLayout& layout,
                            rack::math::Rect area, bool centered = false) {
  if (layout.lines.empty()) return;
  if (centered) {
    float sx = std::min((area.size.x - 2) / std::max(1.f, layout.ink.size.x),
                        (area.size.y - 2) / std::max(1.f, layout.ink.size.y));
    float sy = std::min((area.size.y - 2) / std::max(1.f, layout.ink.size.y),
                        sx * 1.2f);
    nvgSave(vg);
    nvgTranslate(vg, area.getCenter().x,
                 area.getCenter().y - layout.ink.getCenter().y * sy);
    nvgScale(vg, sx, sy);
    nvgFontSize(vg, layout.fontSize);
    for (const auto& line : layout.lines) {
      float bounds[4];
      nvgTextBounds(vg, 0, line.y, name.c_str() + line.start,
                    name.c_str() + line.end, bounds);
      nvgText(vg, -(bounds[0] + bounds[2]) * .5f, line.y,
              name.c_str() + line.start, name.c_str() + line.end);
    }
    nvgRestore(vg);
    return;
  }
  float stretch = (area.size.y - 2) / std::max(1.f, layout.ink.size.y);
  nvgSave(vg);
  nvgTranslate(vg, area.pos.x + 1 - std::min(0.f, layout.ink.pos.x),
               area.getBottom() - 1 - layout.ink.getBottom() * stretch);
  nvgScale(vg, 1, stretch);
  nvgFontSize(vg, layout.fontSize);
  // NanoVG's font raster scale changes under stretch/zoom. Re-running its
  // text-box wrapper here can add a line that was absent during measurement.
  // Draw the measured lines directly; never wrap a second time.
  for (const auto& line : layout.lines)
    nvgText(vg, 0, line.y, name.c_str() + line.start, name.c_str() + line.end);
  nvgRestore(vg);
}
}  // namespace drawing
}  // namespace beekapoo
