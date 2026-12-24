#pragma once
#include <jansson.h>

#include <array>

#include "BeekapooModuleLayout.hpp"
#include "BeekapooParamLayout.hpp"
#include "BeekapooPortLayout.hpp"

namespace beekapoo {
// A plan contains only layout results in Rack units, never handles, pointers
// or live quantities. Source indices refer to the ordered inputs to a pass.
struct PanelGeometry {
  struct Params {
    std::string key;
    std::vector<ParamCell> cells;
  };
  struct Jacks {
    std::string key;
    std::vector<PortCell> cells;
  };
  std::string blockKey;
  std::vector<ModuleGroupRect> blocks;
  std::vector<Params> params;
  std::vector<Jacks> ports;
  size_t paramPass = 0, portPass = 0;
  void begin() { paramPass = portPass = 0; }
  void finish() {
    params.resize(paramPass);
    ports.resize(portPass);
  }
  Params& nextParams() {
    if (params.size() <= paramPass) params.emplace_back();
    return params[paramPass++];
  }
  Jacks& nextPorts() {
    if (ports.size() <= portPass) ports.emplace_back();
    return ports[portPass++];
  }
  static std::string area(float w, float h) {
    return std::to_string(std::lround(w * 100)) + "," +
           std::to_string(std::lround(h * 100));
  }
  // Engine changes never invalidate a valid record. Only the wire format
  // determines whether the record can be decoded.
  int engineVersion = 1;
  json_t* write() const {
    auto* b = json_array();
    auto* p = json_array();
    auto* j = json_array();
    for (auto c : blocks)
      json_array_append_new(b, json_pack("[ffff]", double(c.x), double(c.y),
                                         double(c.width), double(c.height)));
    for (const auto& pass : params) {
      auto* rows = json_array();
      for (const auto& c : pass.cells)
        json_array_append_new(
            rows, json_pack("[iffffffibffs]", c.index, double(c.x), double(c.y),
                            double(c.diameter), double(c.labelWidth),
                            double(c.labelScale), double(c.labelHeight),
                            c.block, int(c.fixedCaption), double(c.captionX),
                            double(c.captionY), c.captionText.c_str()));
      json_array_append_new(p, json_pack("[so]", pass.key.c_str(), rows));
    }
    for (const auto& pass : ports) {
      auto* rows = json_array();
      for (auto c : pass.cells)
        json_array_append_new(
            rows,
            json_pack("[ffffffffb]", double(c.jack.x), double(c.jack.y),
                      double(c.jack.w), double(c.jack.h), double(c.label.x),
                      double(c.label.y), double(c.label.w), double(c.label.h),
                      int(c.large)));
      json_array_append_new(j, json_pack("[so]", pass.key.c_str(), rows));
    }
    return json_pack("{s:i,s:s,s:o,s:o,s:o}", "engine", engineVersion, "key",
                     blockKey.c_str(), "blocks", b, "params", p, "ports", j);
  }
  bool decode(json_t* obj) {
    const char* key;
    json_t *b, *p, *j;
    if (json_unpack(obj, "{s:i,s:s,s:o,s:o,s:o}", "engine", &engineVersion,
                    "key", &key, "blocks", &b, "params", &p, "ports", &j) ||
        !json_is_array(b) || !json_is_array(p) || !json_is_array(j))
      return false;
    blockKey = key;
    size_t i, k;
    json_t *pass, *row, *rows;
    auto valid = [](double x, double y, double w, double h) {
      return x >= -1 && y >= -1 && w >= 0 && h >= 0 && x + w <= 30001 &&
             y + h <= 381;
    };
    json_array_foreach(b, i, row) {
      double x, y, w, h;
      if (json_unpack(row, "[FFFF]", &x, &y, &w, &h) || !valid(x, y, w, h) ||
          w < 1 || h < 1)
        return false;
      blocks.push_back({float(x), float(y), float(w), float(h)});
    }
    json_array_foreach(p, i, pass) {
      if (json_unpack(pass, "[so]", &key, &rows) || !json_is_array(rows))
        return false;
      params.emplace_back();
      auto& result = params.back();
      result.key = key;
      std::vector<bool> seen(json_array_size(rows));
      json_array_foreach(rows, k, row) {
        int index, block, fixed;
        double x, y, d, w, s, h, cx, cy;
        const char* text;
        if (json_unpack(row, "[iFFFFFFibFFs]", &index, &x, &y, &d, &w, &s, &h,
                        &block, &fixed, &cx, &cy, &text) ||
            index < 0 || size_t(index) >= seen.size() || seen[index] ||
            d <= 0 || d > 380 || s < 0 || s > 10 || !valid(x, y, 0, 0) ||
            !valid(cx, cy, 0, 0) || !valid(0, 0, w, h))
          return false;
        seen[index] = true;
        result.cells.emplace_back(index, x, y, d, w, s, h);
        auto& c = result.cells.back();
        c.block = block;
        c.fixedCaption = fixed;
        c.captionX = cx;
        c.captionY = cy;
        c.captionText = text;
      }
    }
    json_array_foreach(j, i, pass) {
      if (json_unpack(pass, "[so]", &key, &rows) || !json_is_array(rows))
        return false;
      ports.emplace_back();
      auto& result = ports.back();
      result.key = key;
      json_array_foreach(rows, k, row) {
        int large;
        double x, y, w, h, l, t, a, d;
        if (json_unpack(row, "[FFFFFFFFb]", &x, &y, &w, &h, &l, &t, &a, &d,
                        &large) ||
            !valid(x, y, w, h) || !valid(l, t, a, d) || w <= 0 || h <= 0)
          return false;
        PortCell c;
        c.jack = {float(x), float(y), float(w), float(h)};
        c.label = {float(l), float(t), float(a), float(d)};
        c.large = large;
        result.cells.push_back(c);
      }
    }
    return true;
  }
};
using Layouts = std::array<PanelGeometry, 4>;
inline void writeLayouts(json_t* root, const Layouts& views) {
  auto* data = json_array();
  for (auto& v : views) json_array_append_new(data, v.write());
  json_object_set_new(root, "panelLayouts",
                      json_pack("{s:i,s:o}", "format", 1, "views", data));
}
inline Layouts readLayouts(json_t* root) {
  Layouts result;
  auto* data = json_object_get(root, "panelLayouts");
  if (json_integer_value(json_object_get(data, "format")) != 1) return result;
  auto* views = json_object_get(data, "views");
  for (size_t i = 0; i < result.size(); ++i) {
    PanelGeometry parsed;
    if (parsed.decode(json_array_get(views, i))) result[i] = std::move(parsed);
  }
  return result;
}
}  // namespace beekapoo
