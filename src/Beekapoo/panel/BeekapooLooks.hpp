#pragma once
#include "BeekapooCustomLabels.hpp"
#include "BeekapooCustomLayout.hpp"

namespace beekapoo {
// Keep named style IDs in patch data. The renderer may grow additional
// backends without changing a saved control's identity or mapping.
enum FaceKind {
  Generated,
  Ebony,
  Ivory,
  Metal,
  Needle,
  Dot,
  Skirt,
  Odd,
  Toggle,
  Lamp,
  Square,
  Warped
};
struct FaceSpec {
  const char* id;
  const char* title;
  FaceKind kind;
};
inline const std::vector<FaceSpec>& faceCatalog(bool button) {
  static const std::vector<FaceSpec> knobs = {
      {"auto", "Auto", Generated},  {"bouman", "Bouman", Ebony},
      {"walsh", "Walsh", Ivory},    {"berger", "Berger", Metal},
      {"podein", "Podein", Needle}, {"yelle", "Yelle", Dot},
      {"skoula", "Skoula", Skirt},  {"hatchette", "Hatchette", Odd}};
  static const std::vector<FaceSpec> buttons = {{"auto", "Auto", Generated},
                                                {"bobo", "Bobo", Toggle},
                                                {"sherels", "Sherels", Lamp},
                                                {"brandel", "Brandel", Square},
                                                {"willsie", "Willsie", Warped}};
  return button ? buttons : knobs;
}
inline const FaceSpec& faceSpec(bool button, const std::string& id) {
  for (auto& s : faceCatalog(button))
    if (id == s.id) return s;
  return faceCatalog(button).front();
}
enum CaptionMode { Natural, Separate, Numbered, Plain };
inline const char* captionName(int mode) {
  static const char* names[] = {"Auto", "Individual", "Numbered", "Unnumbered"};
  return names[mode];
}
struct Look {
  std::string face;
  int grouping = -1, color = -1, weight = 0;
  bool hidden = false;
  bool empty() const {
    return face.empty() && grouping < 0 && color < 0 && !hidden && weight == 0;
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
  std::string knob = "auto", button = "auto";
  int grouping = Natural;
  std::map<LabelKey, Look> overrides;
  const Look& get(LabelKey key) const {
    static const Look none;
    auto it = overrides.find(key);
    return it == overrides.end() ? none : it->second;
  }
  const FaceSpec& style(LabelKey key, bool sw) const {
    auto& f = get(key).face;
    return faceSpec(sw, f.empty() ? (sw ? button : knob) : f);
  }
  int mode(LabelKey key) const {
    int m = get(key).grouping;
    return m < 0 ? grouping : m;
  }
  void write(json_t* root) const {
    json_object_set_new(root, "knobStyle", json_string(knob.c_str()));
    json_object_set_new(root, "switchStyle", json_string(button.c_str()));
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
          json_pack("{s:I,s:i,s:i,s:s,s:i,s:i,s:i,s:b}", "module",
                    json_int_t(k.module), "kind", k.kind, "index", k.index,
                    "style", v.face.c_str(), "mode", v.grouping, "color",
                    v.color, "weight", v.weight, "hidden", int(v.hidden)));
    }
    json_object_set_new(root, "controlLooks", a);
    json_object_set_new(root, "blockLooks", blocks);
  }
  void read(json_t* root) {
    *this = PanelLooks{};
    for (size_t i = 0; i < customPalette.size(); ++i) {
      auto* v = json_array_get(json_object_get(root, "palette"), i);
      if (json_is_integer(v) && json_integer_value(v) >= 0 &&
          json_integer_value(v) <= 0xffffff)
        customPalette[i] = json_integer_value(v);
    }
    if (auto* id = json_string_value(json_object_get(root, "knobStyle")))
      knob = id;
    if (auto* id = json_string_value(json_object_get(root, "switchStyle")))
      button = id;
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
        v.face = face;
        v.hidden = hide;
        overrides[{id, kind, index}] = v;
      }
    }
  }
};
}  // namespace beekapoo
