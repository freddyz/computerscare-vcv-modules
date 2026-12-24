#pragma once
#include "BeekapooCustomLabels.hpp"
#include "BeekapooCustomLayout.hpp"
#include "BeekapooLooks.hpp"

namespace beekapoo {
// Only presentation overrides live here. Keep the existing flat patch keys.
// Labels belong to controls. Ordering belongs to the list displaying them.
enum ControlSize { AutoSize, SmallSize, MediumSize, LargeSize, HugeSize };
inline const char* controlSizeName(int i) {
  static const char* const names[] = {"Auto", "Small", "Medium", "Large",
                                      "Huge"};
  return names[i];
}
inline float sizeRatio(int i) {
  static const float ratios[] = {1.f, .7f, 1.f, 1.4f, 3.f};
  return ratios[i];
}
struct PanelCustomization {
  PanelLooks looks;
  int moduleLabelSize = 13;
  int paramLabelSize = 11;
  std::map<LabelKey, int> sizes;
  int sizeFor(LabelKey key) const {
    auto it = sizes.find(key);
    return it == sizes.end() ? AutoSize : it->second;
  }
  CustomLabels labels;
  PanelOrder order;
  CustomLayout custom;

  void read(json_t* group) {
    looks.read(group);
    sizes.clear();
    auto readSize = [&](const char* name, int fallback) {
      auto n = json_integer_value(json_object_get(group, name));
      return n >= 8 && n <= 20 ? int(n) : fallback;
    };
    moduleLabelSize = readSize("moduleLabelSize", 13);
    paramLabelSize = readSize("paramLabelSize", 11);
    size_t i;
    json_t* entry;
    json_array_foreach(json_object_get(group, "controlSizes"), i, entry) {
      json_int_t id;
      int index, size;
      if (!json_unpack(entry, "{s:I,s:i,s:i}", "module", &id, "index", &index,
                       "size", &size) &&
          id >= 0 && index >= 0 && size >= SmallSize && size <= HugeSize)
        sizes[{id, 0, index}] = size;
    }
    labels = readCustomLabels(json_object_get(group, "customLabels"));
    custom.read(group);
    order.read(json_object_get(group, "panelOrder"));
  }
  void write(json_t* group) const {
    json_object_set_new(group, "customLabels", customLabelsJson(labels));
    json_object_set_new(group, "moduleLabelSize",
                        json_integer(moduleLabelSize));
    json_object_set_new(group, "paramLabelSize", json_integer(paramLabelSize));
    looks.write(group);
    order.write(group);
    custom.write(group);
    if (!sizes.empty()) {
      auto* data = json_array();
      for (auto& entry : sizes) {
        auto key = entry.first;
        json_array_append_new(
            data, json_pack("{s:I,s:i,s:i}", "module", json_int_t(key.module),
                            "index", key.index, "size", entry.second));
      }
      json_object_set_new(group, "controlSizes", data);
    }
  }

  // Merged containers have disjoint member IDs. Keep the destination lists
  // first and append each source's saved lists in their original order.
  void append(const PanelCustomization& source) {
    for (auto& o : source.looks.overrides)
      if (o.first.kind != customHeadingLabel) looks.overrides.insert(o);
    for (auto& b : source.custom.blocks) {
      auto& copy = custom.add(b.title);
      auto style = source.looks.get({b.id, customHeadingLabel, 0});
      if (!style.empty())
        looks.overrides[{copy.id, customHeadingLabel, 0}] = style;
      copy.placeholder = b.placeholder;
      copy.name = b.name;
      copy.params = b.params;
    }
    sizes.insert(source.sizes.begin(), source.sizes.end());
    labels.insert(source.labels.begin(), source.labels.end());
    order.saved.insert(order.saved.end(), source.order.saved.begin(),
                       source.order.saved.end());
  }

  template <class Keep>
  void retainMembers(Keep keep) {
    for (auto it = looks.overrides.begin(); it != looks.overrides.end();)
      if (it->first.kind == customHeadingLabel ? !custom.find(it->first.module)
                                               : !keep(it->first.module))
        it = looks.overrides.erase(it);
      else
        ++it;
    for (auto it = sizes.begin(); it != sizes.end();)
      if (!keep(it->first.module))
        it = sizes.erase(it);
      else
        ++it;
    for (auto it = labels.begin(); it != labels.end();) {
      if (!keep(it->first.module))
        it = labels.erase(it);
      else
        ++it;
    }
    for (auto& b : custom.blocks)
      b.params.erase(
          std::remove_if(b.params.begin(), b.params.end(),
                         [&](const PanelKey& k) { return !keep(k.module); }),
          b.params.end());
    custom.prune();
    auto& keys = order.saved;
    keys.erase(
        std::remove_if(keys.begin(), keys.end(),
                       [&](const PanelKey& key) { return !keep(key.module); }),
        keys.end());
  }
};
}  // namespace beekapoo
