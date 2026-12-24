#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "Beekapoo/panel/BeekapooLabels.hpp"

namespace beekapoo {
struct ParamLayoutItem {
  std::string label;
  int module;
  float scale;
  float preferred = 1;
  bool manualSize = false, hideLabel = false;
  int captionMode = 0;
  float captionWidth = 0;
  ParamLayoutItem(std::string text, int source, float weight = 1)
      : label(std::move(text)), module(source), scale(weight) {}
};
// Break only at whitespace. Oversized words remain intact for fitting/clipping.
inline std::vector<std::string> labelWords(const std::string& text) {
  std::istringstream input(text);
  std::vector<std::string> result;
  for (std::string word; input >> word;) result.push_back(word);
  return result;
}
template <class Measure>
inline std::vector<std::string> wholeWordLines(const std::string& text,
                                               float width, Measure measure) {
  std::vector<std::string> lines;
  for (const auto& word : labelWords(text)) {
    if (lines.empty() || measure(lines.back() + " " + word) > width)
      lines.push_back(word);
    else
      lines.back() += " " + word;
  }
  return lines;
}
// Ignore punctuation, case and numeric channel suffixes when identifying a
// family. Preserve UTF-8 bytes; only ASCII characters are case folded.
inline std::string paramFamily(const std::string& label) {
  std::string key;
  for (unsigned char c : label)
    if (c >= 128 || std::isalpha(c))
      key += char(c >= 128 ? c : std::tolower(c));
  return key.empty() ? label : key;
}
inline int paramNumberCount(const std::string& label) {
  int count = 0;
  bool previousDigit = false;
  for (unsigned char c : label) {
    bool digit = std::isdigit(c);
    if (digit && !previousDigit) ++count;
    previousDigit = digit;
  }
  return count;
}
inline std::string paramNumberPattern(const std::string& label) {
  std::string pattern;
  bool previousDigit = false;
  for (unsigned char c : label) {
    bool digit = std::isdigit(c);
    if (!digit)
      pattern += char(c);
    else if (!previousDigit)
      pattern += '#';
    previousDigit = digit;
  }
  return pattern;
}
inline int paramNumber(const std::string& label) {
  int number = 0;
  for (size_t i = 0; i < label.size(); ++i)
    if (label[i] >= '0' && label[i] <= '9') {
      for (; i < label.size() && label[i] >= '0' && label[i] <= '9'; ++i)
        number = std::min(100000, number * 10 + label[i] - '0');
      break;
    }
  return number;
}
// Compare every numeric component, including matrix coordinates, without
// interpreting a channel label such as 2.10 as a decimal number.
inline std::vector<std::string> paramNumbers(const std::string& label) {
  std::vector<std::string> numbers;
  for (size_t i = 0; i < label.size();) {
    if (!std::isdigit(static_cast<unsigned char>(label[i]))) {
      ++i;
      continue;
    }
    size_t begin = i;
    while (i < label.size() &&
           std::isdigit(static_cast<unsigned char>(label[i])))
      ++i;
    while (begin + 1 < i && label[begin] == '0') ++begin;
    numbers.push_back(label.substr(begin, i - begin));
  }
  return numbers;
}
inline std::string paramFamilyCaption(const std::string& label) {
  std::string common;
  for (unsigned char c : label)
    if (!std::isdigit(c)) common += char(c);
  for (size_t duplicate = common.find("  "); duplicate != std::string::npos;
       duplicate = common.find("  "))
    common.erase(duplicate, 1);
  while (!common.empty() &&
         (common.back() == ' ' || common.back() == '-' || common.back() == '#'))
    common.pop_back();
  return common;
}
struct ParamCell {
  int index;
  float x, y, diameter, labelWidth, labelScale, labelHeight;
  // Block layouts own a single shared caption, independently of knob rows.
  int block = -1;
  bool fixedCaption = false;
  float captionX = 0, captionY = 0;
  std::string captionText;
  ParamCell(int index, float x, float y, float diameter, float labelWidth,
            float labelScale = 1, float labelHeight = 32)
      : index(index),
        x(x),
        y(y),
        diameter(diameter),
        labelWidth(labelWidth),
        labelScale(labelScale),
        labelHeight(labelHeight) {}
};
inline std::vector<std::vector<int>> paramGroups(
    const std::vector<ParamLayoutItem>& items, bool byModule) {
  std::map<std::string, int> frequency;
  for (const auto& item : items) ++frequency[paramFamily(item.label)];
  std::map<std::string, size_t> groupIndex;
  std::vector<std::vector<int>> groups;
  std::vector<int> singles;
  for (int i = 0; i < int(items.size()); ++i) {
    auto family = paramFamily(items[i].label);
    if (!byModule && frequency[family] == 1) {
      singles.push_back(i);
      continue;
    }
    std::string key = byModule ? std::to_string(items[i].module) : family;
    if (!groupIndex.count(key)) {
      groupIndex[key] = groups.size();
      groups.emplace_back();
    }
    groups[groupIndex[key]].push_back(i);
  }
  if (!singles.empty()) groups.push_back(singles);
  // layoutControls already collects each module's parameters by paramId.
  if (byModule) return groups;
  for (auto& group : groups) {
    bool singletonGroup = group == singles;
    std::stable_sort(group.begin(), group.end(), [&](int a, int b) {
      if (singletonGroup) {
        if (items[a].module != items[b].module)
          return items[a].module < items[b].module;
        auto fa = paramFamily(items[a].label), fb = paramFamily(items[b].label);
        if (fa != fb) return fa < fb;
      }
      if (items[a].module != items[b].module)
        return items[a].module < items[b].module;
      auto na = paramNumbers(items[a].label), nb = paramNumbers(items[b].label);
      return std::lexicographical_compare(
          na.begin(), na.end(), nb.begin(), nb.end(),
          [](const std::string& a, const std::string& b) {
            return a.size() != b.size() ? a.size() < b.size() : a < b;
          });
    });
  }
  return groups;
}
// In source order, only adjacent controls may share a caption. A repeated
// name after a different control must not span that intervening control.
// An explicitly ordered list can span several source modules.
inline std::vector<int> paramLayoutOrder(
    const std::vector<ParamLayoutItem>& items, bool ordered) {
  std::vector<int> result;
  if (ordered) {
    for (int i = 0; i < int(items.size()); ++i) result.push_back(i);
  } else
    for (const auto& group : paramGroups(items, false))
      result.insert(result.end(), group.begin(), group.end());
  return result;
}
inline std::vector<std::string> paramCaptionKeys(
    const std::vector<ParamLayoutItem>& items, bool byModule) {
  std::vector<std::string> keys;
  std::string previous;
  for (size_t i = 0; i < items.size(); ++i) {
    auto family = paramFamily(items[i].label);
    if (items[i].hideLabel || items[i].captionMode == Separate)
      family += ":solo:" + std::to_string(i);
    else if (items[i].captionMode)
      family += ":mode:" + std::to_string(items[i].captionMode);
    if (!byModule)
      keys.push_back(family);
    else if (i && items[i].module == items[i - 1].module && family == previous)
      keys.push_back(keys.back());
    else
      keys.push_back(std::to_string(i));
    previous = family;
  }
  return keys;
}
// Dense view: retain every control, choosing the largest regular grid.
inline std::vector<ParamCell> compactParams(
    const std::vector<ParamLayoutItem>& items, float width, float height,
    bool byModule) {
  if (items.empty() || width <= 0 || height <= 0) return {};
  auto order = paramLayoutOrder(items, byModule);
  int columns = 1;
  float size = 0;
  float reservedCaption = 0;
  float captionGap = 6;
  // If full captions could not fit, retain small captions wherever possible
  // instead of making the entire dense grid anonymous. Never trade a usable
  // control for a label: very dense grids still fall back to controls alone.
  // Eight-pixel text needs about ten pixels of line height in our font.
  // Reserve that actual height rather than allocating an unusable 8px slot.
  for (float caption : {24.f, 12.f, 10.f, 0.f}) {
    float separation = caption > 0 && caption <= 10 ? 2.f : 6.f;
    int bestColumns = 1;
    float bestSize = 0;
    for (int cols = 1; cols <= int(items.size()); ++cols) {
      int rows = (int(items.size()) + cols - 1) / cols;
      float gap = std::min(2.f, std::min(width / cols, height / rows) * .08f);
      float candidate = std::min(
          64.f,
          std::min(
              (width - gap * (cols - 1)) / cols,
              (height - (caption > 0 && caption <= 10 ? 0 : gap * (rows - 1))) /
                      rows -
                  (caption > 0 ? caption + separation : 0)));
      if (candidate > bestSize) {
        bestSize = candidate;
        bestColumns = cols;
      }
    }
    float minimum = caption >= 24   ? 30.f
                    : caption >= 12 ? 24.f
                    : caption >= 10 ? 16.f
                                    : 16.f;
    if (caption == 0 || bestSize >= minimum) {
      size = bestSize;
      columns = bestColumns;
      reservedCaption = caption;
      captionGap = separation;
      break;
    }
  }
  if (size <= 0) return {};
  int rows = (int(items.size()) + columns - 1) / columns;
  float rowStep = height / rows;
  // Dense grids often still have vertical room for a small caption. Keep
  // their control sizes; use that space before dropping labels altogether.
  float captionHeight =
      std::max(reservedCaption, std::min(28.f, rowStep - size - captionGap));
  bool captions = size >= 16.f && captionHeight >= 8.f;
  std::vector<ParamCell> cells;
  for (int i = 0; i < int(order.size()); ++i) {
    int row = i / columns, col = i % columns;
    int rowCount = std::min(columns, int(order.size()) - row * columns);
    float columnStep = width / columns;
    float left = (width - rowCount * columnStep) * .5f;
    float variation =
        .94f +
        .06f *
            std::max(0.f, std::min(1.f, (items[order[i]].scale - .7f) / .7f));
    cells.push_back(
        {order[i], left + (col + .5f) * columnStep,
         (row + .5f) * rowStep -
             (captions ? (captionHeight + captionGap) * .5f : 0),
         captions ? std::min(size, std::max(reservedCaption >= 24   ? 30.f
                                            : reservedCaption >= 10 ? 20.f
                                                                    : 16.f,
                                            size * variation))
                  : std::max(std::min(16.f, size), size * variation),
         captions ? columnStep - 2 : 0, .65f, captions ? captionHeight : 0});
    if (captions) {
      // Explicit caption bounds use the full cell and its actual gap. The
      // renderer must not assume the larger spacing of the roomy layout.
      auto& cell = cells.back();
      cell.fixedCaption = true;
      cell.captionX = cell.x;
      // Keep the label with its control when a narrow column leaves spare
      // vertical space. Preserve the row's caption budget for wrapped names.
      cell.captionY = cell.y + cell.diameter * .5f + std::min(3.f, captionGap);
    }
  }
  return cells;
}
// Choose row breaks by available space rather than forcing each group onto
// its own row. Search largest controls first; group order remains stable.
// Manual sizes use one reference diameter across all blocks.
constexpr float manualUnit = 36.f;
inline std::vector<ParamCell> rowParams(
    const std::vector<ParamLayoutItem>& items, float width, float height,
    bool byModule) {
  if (items.empty() || width <= 0 || height <= 0) return {};
  std::vector<std::string> compactLabels;
  compactLabels.reserve(items.size());
  for (const auto& item : items)
    compactLabels.push_back(abbreviatedLabel(item.label, true));
  auto order = paramLayoutOrder(items, byModule);
  const auto keys = paramCaptionKeys(items, byModule);
  auto key = [&](int index) -> const std::string& { return keys[index]; };
  std::map<std::string, int> last, counts;
  for (int i = 0; i < int(order.size()); ++i) {
    last[key(order[i])] = i;
    ++counts[key(order[i])];
  }
  struct Row {
    int begin, end;
    float width, controlHeight, height;
  };
  std::vector<Row> rows;
  std::vector<float> diameters, footprints;
  bool sized =
      std::any_of(items.begin(), items.end(),
                  [](const ParamLayoutItem& item) { return item.manualSize; });
  bool fitted = false;
  float fittedLabelScale = 1;
  // For manual sizes, try every caption allowance and row break before
  // shrinking the controls. Auto retains its preference for full captions.
  float gap = sized ? 4.f : 6.f;
  const float scales[] = {1.f, .8f, .6f};
  for (int pass = 0; pass < (sized ? 19 : 3); ++pass) {
    for (int trial = 0; trial < (sized ? 3 : 25); ++trial) {
      float labelScale = scales[sized ? trial : pass];
      float minimum = width < 90 || labelScale < 1 ? 32.f : 36.f;
      int base = 64 - 2 * trial;
      diameters.clear();
      footprints.clear();
      for (int index : order) {
        float variation = std::max(.85f, std::min(1.15f, items[index].scale));
        float size = std::min(
            width - 2, std::max(minimum, std::min(64.f, base * variation)));
        if (sized) {
          float ratio =
              items[index].manualSize ? items[index].preferred : variation;
          // Compress the range toward a usable minimum instead of clamping
          // Small, Medium and Large to the same diameter.
          float target = manualUnit * ratio;
          size =
              std::min(width - 2, 14.f + (target - 14.f) * (20 - pass) / 20.f);
        }
        diameters.push_back(size);
        const auto& text =
            labelScale < 1 ? compactLabels[index] : items[index].label;
        float caption = labelScale < 1 ? 0 : items[index].captionWidth;
        if (caption <= 0)
          for (const auto& word : labelWords(text))
            caption = std::max(caption, float(word.size()) * 7.f + 4);
        if (items[index].hideLabel) caption = 0;
        footprints.push_back(std::max(
            size, std::min(width, caption * labelScale) / counts[key(index)]));
      }
      // Keep a small matching family together when it can fit at normal
      // size. Extra vertical room must not turn a balanced group into 2+1.
      std::map<std::string, bool> keepTogether;
      std::map<std::string, float> familyWidths;
      for (int i = 0; i < int(order.size()); ++i)
        familyWidths[key(order[i])] += footprints[i] + 6;
      bool familyTooWide = false;
      for (const auto& entry : counts) {
        bool keep = !sized && entry.second > 1 &&
                    entry.second * 36 + (entry.second - 1) * 6 <= width;
        keepTogether[entry.first] = keep;
        familyTooWide |= keep && familyWidths[entry.first] - 6 > width;
      }
      if (familyTooWide) continue;
      const int count = int(order.size());
      std::vector<float> cost(count + 1, INFINITY);
      std::vector<Row> choices(count);
      cost[count] = 0;
      for (int begin = count - 1; begin >= 0; --begin) {
        float occupied = 0, tallest = 0;
        float captionSpace = 0;
        for (int end = begin; end < count; ++end) {
          occupied += footprints[end] + (end > begin ? gap : 0);
          if (occupied > width + .01f) break;
          tallest = std::max(tallest, diameters[end]);
          if (!items[order[end]].hideLabel && last[key(order[end])] == end) {
            int words = 0;
            const auto& text = labelScale < 1 ? compactLabels[order[end]]
                                              : items[order[end]].label;
            for (const auto& word : labelWords(text))
              words += std::any_of(
                  word.begin(), word.end(),
                  [](unsigned char c) { return c >= 128 || std::isalpha(c); });
            captionSpace = std::max(captionSpace,
                                    (words > 1 ? 32.f : 18.f) * labelScale + 6);
          }
          float rowHeight = tallest + std::max(6.f, captionSpace);
          if (end + 1 < count && key(order[end]) == key(order[end + 1]) &&
              keepTogether[key(order[end])])
            continue;
          // A tiny tie-break keeps matching controls together without wasting
          // a whole row to enforce a group boundary.
          float split =
              end + 1 < count && key(order[end]) == key(order[end + 1]) ? .01f
                                                                        : 0;
          float candidate = rowHeight + cost[end + 1] + split;
          if (candidate < cost[begin]) {
            cost[begin] = candidate;
            choices[begin] = {begin, end + 1, occupied, tallest, rowHeight};
          }
        }
      }
      rows.clear();
      float used = 0;
      for (int begin = 0; begin < count;) {
        const auto& row = choices[begin];
        if (row.end <= begin) break;
        rows.push_back(row);
        used += row.height;
        begin = row.end;
      }
      if (used <= height && !rows.empty() && rows.back().end == count) {
        fitted = true;
        fittedLabelScale = labelScale;
        break;
      }
    }
    if (fitted) break;
  }
  if (!fitted) {
    auto cells = compactParams(items, width, height, byModule);
    if (sized && !cells.empty()) {
      // The same compact cell should give the same result regardless
      // of the sizes of its neighbours. Reserve the full cell for Huge.
      float limit = INFINITY;
      for (const auto& c : cells) limit = std::min(limit, c.diameter);
      float minimum = std::min(14.f, limit);
      float fraction = (limit - minimum) / (manualUnit * 3.f - minimum);
      for (auto& c : cells) {
        float target = manualUnit * items[c.index].preferred;
        c.diameter = minimum + fraction * (target - minimum);
        if (c.fixedCaption) c.captionY = c.y + c.diameter * .5f + 2;
      }
    }
    return cells;
  }
  std::vector<ParamCell> cells;
  float y = 0;
  float spare = height;
  for (const auto& row : rows) spare -= row.height;
  float extraHeight =
      sized ? std::min(14.f, std::max(0.f, spare) / rows.size()) : 0.f;
  for (const auto& row : rows) {
    if (y + row.height > height + .01f) break;
    // Let captions wrap into unused space, particularly below smaller
    // neighbours of a large knob. Keep the controls centred in their cells.
    float extraWidth = sized ? std::min(20.f, std::max(0.f, width - row.width) /
                                                  (row.end - row.begin))
                             : 0.f;
    float x = (width - row.width - extraWidth * (row.end - row.begin)) * .5f;
    for (int column = row.begin; column < row.end; ++column) {
      float span = footprints[column] + extraWidth;
      float center = x + span * .5f;
      float before = column == row.begin ? 0 : x - gap / 2;
      float after = column + 1 == row.end ? width : x + span + gap / 2;
      float captionWidth =
          std::max(8.f, 2 * std::min(center - before, after - center) - 2);
      cells.push_back(
          {order[column], center, y + row.controlHeight * .5f,
           diameters[column], captionWidth, fittedLabelScale,
           std::max(0.f,
                    row.height - row.controlHeight - 6 + extraHeight +
                        (sized && counts[key(order[column])] == 1
                             ? (row.controlHeight - diameters[column]) * .5f
                             : 0.f))});
      x += span + gap;
    }
    y += row.height + extraHeight;
  }
  return cells;
}
}  // namespace beekapoo

#include "Beekapoo/panel/BeekapooParamBlocks.hpp"
