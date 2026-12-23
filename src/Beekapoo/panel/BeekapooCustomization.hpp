#pragma once
#include "BeekapooCustomLabels.hpp"
#include "BeekapooOrder.hpp"

namespace beekapoo {
// Only presentation overrides live here. Keep the existing flat patch keys.
// Labels belong to controls. Ordering belongs to the list displaying them.
struct PanelCustomization {
  CustomLabels labels;
  PanelOrder order;

  void read(json_t* group) {
    labels = readCustomLabels(json_object_get(group, "customLabels"));
    order.read(json_object_get(group, "panelOrder"));
  }
  void write(json_t* group) const {
    json_object_set_new(group, "customLabels", customLabelsJson(labels));
    order.write(group);
  }

  // Merged containers have disjoint member IDs. Keep the destination lists
  // first and append each source's saved lists in their original order.
  void append(const PanelCustomization& source) {
    labels.insert(source.labels.begin(), source.labels.end());
    order.saved.insert(order.saved.end(), source.order.saved.begin(),
                       source.order.saved.end());
  }

  template <class Keep>
  void retainMembers(Keep keep) {
    for (auto it = labels.begin(); it != labels.end();) {
      if (!keep(it->first.module))
        it = labels.erase(it);
      else
        ++it;
    }
    auto& keys = order.saved;
    keys.erase(
        std::remove_if(keys.begin(), keys.end(),
                       [&](const PanelKey& key) { return !keep(key.module); }),
        keys.end());
  }
};
}  // namespace beekapoo
