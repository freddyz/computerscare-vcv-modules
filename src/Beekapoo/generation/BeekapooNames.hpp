#pragma once
// Rack supplies only the asset location and warning logger. Naming is pure C++.
namespace generated {
inline const beekapoo_names::Configuration& nameConfiguration() {
  static const auto config = []() {
    auto path =
        asset::plugin(pluginInstance, "res/programs/beekapoo-names.json");
    auto* data = json_load_file(path.c_str(), 0, nullptr);
    DEFER({ json_decref(data); });
    return beekapoo_names::configurationFromJson(data);
  }();
  return config;
}
inline std::string topologyName(const PatchIdentity& identity) {
  try {
    std::string error;
    auto result = beekapoo_names::name(nameConfiguration(), identity, &error);
    if (!error.empty()) WARN("Beekapoo naming: %s", error.c_str());
    return result;
  } catch (const std::exception& e) {
    WARN("Beekapoo naming: %s", e.what());
  }
  return "Beek " + std::to_string(identity.wiring);
}
inline std::string name(unsigned entropy = random::u32()) {
  PatchIdentity identity;
  identity.wiring = entropy;
  return topologyName(identity);
}
}  // namespace generated
