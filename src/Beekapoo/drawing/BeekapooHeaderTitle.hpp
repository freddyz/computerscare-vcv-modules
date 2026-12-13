#pragma once
#include <algorithm>
#include <rack.hpp>
#include <string>
#include <vector>

#include "../../ComputerscareDisplayBounds.hpp"
#include "../../ComputerscareFontGlyphs.hpp"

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
// Break at words and useful separators, keeping punctuation on the preceding
// line. Numeric decimals and apostrophes remain part of their word.
inline std::vector<HeaderTitleLine> headerTitleRows(NVGcontext* vg,
                                                    const std::string& name,
                                                    float width) {
  std::vector<HeaderTitleLine> rows;
  auto character = [&](size_t& pos) {
    uint32_t cp = static_cast<unsigned char>(name[pos++]);
    int count = cp < 0x80 ? 0 : cp < 0xe0 ? 1 : cp < 0xf0 ? 2 : 3;
    if (count) cp &= (1u << (6 - count)) - 1;
    for (int i = 0; i < count && pos < name.size(); ++i)
      cp = (cp << 6) | (static_cast<unsigned char>(name[pos++]) & 0x3f);
    using namespace computerscare::type;
    if (cp >= glyphPrivateBase &&
        cp < glyphPrivateBase + std::size_t(std::end(glyphCodepoints) -
                                            std::begin(glyphCodepoints)) *
                                    glyphVariants)
      cp = glyphCodepoints[(cp - glyphPrivateBase) / glyphVariants];
    return cp;
  };
  size_t start = 0, end = 0;
  auto whitespace = [](char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
  };
  while (start < name.size() && whitespace(name[start])) ++start;
  end = start;
  for (size_t cursor = start; cursor < name.size();) {
    while (cursor < name.size() && whitespace(name[cursor])) ++cursor;
    if (cursor == name.size()) break;
    size_t token = cursor;
    uint32_t previous = 0;
    while (cursor < name.size() && !whitespace(name[cursor])) {
      uint32_t c = character(cursor);
      size_t peek = cursor;
      uint32_t next = peek < name.size() ? character(peek) : 0;
      bool decimal = c == '.' && previous >= '0' && previous <= '9' &&
                     next >= '0' && next <= '9';
      if (c == '-' || c == '_' || c == '/' || c == ':' ||
          (c == '.' && !decimal))
        break;
      previous = c;
    }
    float measured = nvgTextBounds(vg, 0, 0, name.c_str() + start,
                                   name.c_str() + cursor, nullptr);
    if (end > start && measured > width) {
      rows.push_back({start, end, 0});
      start = token;
    }
    end = cursor;
  }
  if (end > start) rows.push_back({start, end, 0});
  return rows;
}
inline float fitHeaderTitle(NVGcontext* vg, const std::string& name,
                            rack::math::Vec size) {
  nvgTextLetterSpacing(vg, 0);
  nvgTextLineHeight(vg, 1);
  const float width = std::max(1.f, size.x - 2);
  for (int halfPoints = 48; halfPoints >= 2; --halfPoints) {
    float fontSize = halfPoints * .5f;
    nvgFontSize(vg, fontSize);
    auto rows = headerTitleRows(vg, name, width);
    const float lineHeight = fontSize * .95f;
    bool fits = rows.empty() ||
                (rows.size() - 1) * lineHeight + fontSize * .8f <= size.y - 2;
    for (const auto& row : rows)
      fits &= nvgTextBounds(vg, 0, 0, name.c_str() + row.start,
                            name.c_str() + row.end, nullptr) <= width;
    if (fits) return fontSize;
  }
  return 1;
}
inline HeaderTitleLayout layoutHeaderTitle(NVGcontext* vg,
                                           const std::string& name,
                                           rack::math::Vec size) {
  HeaderTitleLayout layout;
  layout.fontSize = fitHeaderTitle(vg, name, size);
  nvgFontSize(vg, layout.fontSize);
  float lineHeight = 0, ascender = 0;
  nvgTextMetrics(vg, &ascender, nullptr, nullptr);
  lineHeight = layout.fontSize * .95f;
  const char* begin = name.c_str();
  auto rows = headerTitleRows(vg, name, std::max(1.f, size.x - 2));
  float y = 0;
  rack::math::Vec minimum(INFINITY, INFINITY), maximum(-INFINITY, -INFINITY);
  for (const auto& row : rows) {
    const char* rowStart = begin + row.start;
    const char* rowEnd = begin + row.end;
    float bounds[4];
    nvgTextBounds(vg, 0, y, rowStart, rowEnd, bounds);
    // NanoVG returns line spacing vertically, including empty space above
    // and below the letters. Fit the actual Display font outlines instead.
    float top = INFINITY, bottom = -INFINITY;
    for (const char* p = rowStart; p < rowEnd;) {
      uint32_t cp = static_cast<unsigned char>(*p++);
      int continuation = cp < 0x80 ? 0 : cp < 0xe0 ? 1 : cp < 0xf0 ? 2 : 3;
      if (continuation) cp &= (1u << (6 - continuation)) - 1;
      for (int n = 0; n < continuation && p < rowEnd; ++n)
        cp = (cp << 6) | (static_cast<unsigned char>(*p++) & 0x3f);
      if (cp == ' ' || cp == '\t' || cp == 0xa0) continue;
      const auto& glyphs = computerscare::type::displayGlyphBounds;
      auto* glyph =
          std::lower_bound(std::begin(glyphs), std::end(glyphs), cp,
                           [](const computerscare::type::DisplayGlyphBounds& a,
                              uint32_t b) { return a.codepoint < b; });
      float units = layout.fontSize / computerscare::type::displayFontHeight;
      bool known = glyph != std::end(glyphs) && glyph->codepoint == cp;
      top =
          std::min(top, known ? y + ascender - glyph->top * units : bounds[1]);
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
        {size_t(rowStart - begin), size_t(rowEnd - begin), y});
    y += lineHeight;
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
  float scale = std::min((area.size.x - 2) / std::max(1.f, layout.ink.size.x),
                         (area.size.y - 2) / std::max(1.f, layout.ink.size.y));
  float stretch = std::min(
      scale * 1.2f, (area.size.y - 2) / std::max(1.f, layout.ink.size.y));
  nvgSave(vg);
  nvgTranslate(vg, area.pos.x + 1 - std::min(0.f, layout.ink.pos.x),
               layout.lines.size() == 1
                   ? area.getCenter().y - layout.ink.getCenter().y * stretch
                   : area.getBottom() - 1 - layout.ink.getBottom() * stretch);
  nvgScale(vg, scale, stretch);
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
