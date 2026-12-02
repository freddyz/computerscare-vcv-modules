#pragma once
// Rack supplies the asset location, optional random seed and warning output.
// All vocabulary parsing and deterministic generation live outside Rack.
namespace generated {
inline std::string name(unsigned entropy = random::u32()) {
  auto path = asset::plugin(pluginInstance, "res/programs/beekapoo-names.json");
  auto* data = json_load_file(path.c_str(), 0, nullptr);
  DEFER({ json_decref(data); });
  try {
    auto catalogue = beekapoo_names::catalogueFromJson(data);
    std::string error;
    auto result = beekapoo_names::name(catalogue, entropy, &error);
    if (!error.empty()) WARN("Beekapoo naming: %s", error.c_str());
    return result;
  } catch (const std::exception& e) {
    WARN("Beekapoo naming: %s", e.what());
  }
  return beekapoo_names::fallback(entropy);
}
inline std::string topologyName(uint64_t hash) {
  return name(beekapoo_names::topologySeed(hash));
}
}  // namespace generated
