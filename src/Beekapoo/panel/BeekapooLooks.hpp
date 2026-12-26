#pragma once
#include "BeekapooCustomLabels.hpp"
#include "BeekapooCustomLayout.hpp"
#include "BeekapooLabels.hpp"

namespace beekapoo {
// Keep named style IDs in patch data. The renderer may grow additional
// backends without changing a saved control's identity or mapping.
enum FaceKind { Generated, Ebony, Ivory, Metal, Needle, Dot, Skirt, Wing };
struct FaceSpec {
  const char* id;
  const char* title;
  FaceKind kind;
};
inline const std::vector<FaceSpec>& faceCatalog() {
  static const std::vector<FaceSpec> knobs = {
      {"auto", "Auto", Generated},  {"bouman", "Drury", Ebony},
      {"walsh", "Walsh", Ivory},    {"berger", "Berger", Metal},
      {"podein", "Hejduk", Needle}, {"yelle", "Rice", Dot},
      {"skoula", "Dante", Skirt},   {"hatchette", "Reed", Wing}};
  return knobs;
}
inline const FaceSpec& faceSpec(const std::string& id) {
  for (auto& s : faceCatalog())
    if (id == s.id) return s;
  return faceCatalog().front();
}

inline const char* captionName(int mode) {
  static const char* names[] = {"Auto", "Individual", "Numbered", "Unnumbered"};
  return names[mode];
}
enum KnobFinish { PanelFinish = -1, AutoFinish, LightFinish, DarkFinish };
inline const char* finishName(int finish) {
  static const char* names[] = {"Panel", "Auto", "Light", "Dark"};
  return names[finish + 1];
}
inline int readFinish(json_t* obj, int fallback) {
  auto* value = json_object_get(obj, "knobFinish");
  auto n = json_integer_value(value);
  return json_is_integer(value) && n >= AutoFinish && n <= DarkFinish
             ? int(n)
             : fallback;
}
struct Look {
  int finish = PanelFinish;
  std::string face;
  int grouping = -1, color = -1, weight = 0;
  bool hidden = false;
  bool empty() const {
    return finish == PanelFinish && face.empty() && grouping < 0 && color < 0 &&
           !hidden && weight == 0;
  }
};
using Palette = std::array<int, 6>;
inline const Palette& presetPalette(int i) {
  static const Palette colors[] = {
      {{0x204652, 0x387672, 0x92c4b9, 0xc8dad3, 0xf4dda1, 0xd48b74}},
      {{0x412f44, 0x722741, 0xad423d, 0xed9960, 0xe8bd60, 0xf7e4bf}},
      {{0x222429, 0x474951, 0x6a6970, 0xa09fa1, 0xcdcbc5, 0xeceae1}}};
  return colors[i];
}
struct PanelLooks {
  Palette customPalette = presetPalette(0);
  std::string theme = "auto";
  int grouping = Natural;
  int finish = AutoFinish;
  std::map<LabelKey, Look> overrides;
  bool hasPanelSettings() const {
    return theme != "auto" || finish != AutoFinish || grouping != Natural ||
           customPalette != presetPalette(0);
  }
  const Look& get(LabelKey key) const {
    static const Look none;
    auto it = overrides.find(key);
    return it == overrides.end() ? none : it->second;
  }
  const FaceSpec& style(LabelKey key) const {
    auto& f = get(key).face;
    return faceSpec(f.empty() ? theme : f);
  }
  int knobFinish(LabelKey key) const {
    int choice = get(key).finish;
    return choice == PanelFinish ? finish : choice;
  }
  int mode(LabelKey key) const {
    int m = get(key).grouping;
    return m < 0 ? grouping : m;
  }
  void write(json_t* root) const {
    json_object_set_new(root, "knobFinish", json_integer(finish));
    json_object_set_new(root, "controlTheme", json_string(theme.c_str()));
    json_object_set_new(root, "captionMode", json_integer(grouping));
    auto* a = json_array();
    auto* palette = json_array();
    for (int rgb : customPalette)
      json_array_append_new(palette, json_integer(rgb));
    json_object_set_new(root, "palette", palette);
    auto* blocks = json_array();
    for (auto& o : overrides) {
      auto k = o.first;
      auto& v = o.second;
      if (v.empty()) continue;
      json_array_append_new(
          k.kind == customHeadingLabel ? blocks : a,
          json_pack("{s:I,s:i,s:i,s:s,s:i,s:i,s:i,s:b,s:i}", "module",
                    json_int_t(k.module), "kind", k.kind, "index", k.index,
                    "style", v.face.c_str(), "mode", v.grouping, "color",
                    v.color, "weight", v.weight, "hidden", int(v.hidden),
                    "knobFinish", v.finish));
    }
    json_object_set_new(root, "controlLooks", a);
    json_object_set_new(root, "blockLooks", blocks);
  }
  void read(json_t* root) {
    *this = PanelLooks{};
    finish = readFinish(root, AutoFinish);
    for (size_t i = 0; i < customPalette.size(); ++i) {
      auto* v = json_array_get(json_object_get(root, "palette"), i);
      if (json_is_integer(v) && json_integer_value(v) >= 0 &&
          json_integer_value(v) <= 0xffffff)
        customPalette[i] = json_integer_value(v);
    }
    if (auto* id = json_string_value(json_object_get(root, "controlTheme")))
      theme = id;
    auto m = json_integer_value(json_object_get(root, "captionMode"));
    if (m >= 0 && m <= Plain) grouping = m;
    for (bool block : {false, true}) {
      json_t* row;
      size_t i;
      json_array_foreach(
          json_object_get(root, block ? "blockLooks" : "controlLooks"), i,
          row) {
        json_int_t id;
        int kind, index, hide;
        const char* face;
        Look v;
        if (json_unpack(row, "{s:I,s:i,s:i,s:s,s:i,s:i,s:i,s:b}", "module", &id,
                        "kind", &kind, "index", &index, "style", &face, "mode",
                        &v.grouping, "color", &v.color, "weight", &v.weight,
                        "hidden", &hide) ||
            id < 0 || index < 0 || kind < 0 || kind > customHeadingLabel ||
            block != (kind == customHeadingLabel) || v.grouping < -1 ||
            v.grouping > Plain || v.color < -1 || v.color > 0xffffff ||
            v.weight < 0 || v.weight > 4)
          continue;
        v.finish = readFinish(row, PanelFinish);
        v.face = face;
        v.hidden = hide;
        overrides[{id, kind, index}] = v;
      }
    }
  }
};
}  // namespace beekapoo
