// Small standalone driver. Uses Jansson and the same C++ generator as Beek.
#include <iostream>
#include <stdexcept>

#include "Beekapoo/generation/BeekapooNameJson.hpp"

int main(int argc, char** argv) {
  try {
    if (argc != 5) throw std::runtime_error("Usage: names vocabulary.json count first-seed baseline|tiered|spectrum|examples.json");
    unsigned long long count = std::stoull(argv[2]);
    unsigned long long first = std::stoull(argv[3], nullptr, 0);
    if (first > UINT32_MAX || count > uint64_t(UINT32_MAX) + 1 - first)
      throw std::runtime_error("Seeds must fit in the existing 32-bit naming seed");
    json_error_t error;
    auto* data = json_load_file(argv[1], 0, &error);
    if (!data) throw std::runtime_error(error.text);
    auto catalogue = beekapoo_names::catalogueFromJson(data);
    auto configuration = beekapoo_names::configurationFromJson(data);
    json_decref(data);
    std::string mode = argv[4];
    if (mode == "spectrum") {
      std::cout << "format\tindex\tname\n";
      uint64_t start = 0;
      const auto& config = configuration.indexed;
      for (size_t f = 0; f < config.formats.size(); ++f) {
        const auto& format = config.formats[f];
        size_t amount = count / config.formats.size() + (f < count % config.formats.size());
        for (size_t n = 0; n < amount; ++n) {
          bool found = false;
          for (unsigned attempt = 0; attempt < 64; ++attempt) {
            uint64_t seed = beekapoo::mixIdentity(first + n, beekapoo::mixIdentity(f, attempt));
            uint64_t index = start + seed % format.size;
            auto name = beekapoo_names::indexedNameAt(config, index);
            if (!beekapoo_names::allowedName(config, name)) continue;
            std::cout << format.id << '\t' << index << '\t' << name << '\n';
            found = true;
            break;
          }
          if (!found) throw std::runtime_error("No allowed example in naming range");
        }
        start += format.size;
      }
      return 0;
    }
    if (mode != "baseline" && mode != "tiered") {
      auto* examples = json_load_file(mode.c_str(), 0, &error);
      if (!examples || !json_is_array(examples)) throw std::runtime_error("Expected example topology array");
      std::cout << "group\tvariant\twiring\tname\n";
      for (size_t i = 0; i < json_array_size(examples); ++i) {
        auto* example = json_array_get(examples, i);
        std::vector<std::string> modules;
        std::vector<beekapoo::StyleCable> cables;
        auto* nodes = json_object_get(example, "modules");
        for (size_t n = 0; n < json_array_size(nodes); ++n) {
          const char* descriptor = json_string_value(json_array_get(nodes, n));
          if (!descriptor) throw std::runtime_error("Expected module descriptor");
          modules.emplace_back(descriptor);
        }
        auto* wires = json_object_get(example, "cables");
        for (size_t n = 0; n < json_array_size(wires); ++n) {
          auto* wire = json_array_get(wires, n);
          if (json_array_size(wire) != 4) throw std::runtime_error("Expected four cable endpoints");
          cables.emplace_back(json_integer_value(json_array_get(wire, 0)), json_integer_value(json_array_get(wire, 1)), json_integer_value(json_array_get(wire, 2)), json_integer_value(json_array_get(wire, 3)));
        }
        auto identity = beekapoo::patchIdentity(modules, cables);
        const char* group = json_string_value(json_object_get(example, "group"));
        std::cout << (group ? group : "?") << '\t' << json_integer_value(json_object_get(example, "variant"))
                  << '\t' << identity.wiring << '\t' << beekapoo_names::name(configuration, identity) << '\n';
      }
      json_decref(examples);
      return 0;
    }
    for (uint64_t i = 0; i < count; ++i) {
      unsigned seed = unsigned(first + i);
      beekapoo::PatchIdentity identity;
      identity.manufacturerTypes = beekapoo::mixIdentity(seed, 1);
      identity.manufacturers = beekapoo::mixIdentity(seed, 2);
      identity.types = beekapoo::mixIdentity(seed, 3);
      identity.modules = beekapoo::mixIdentity(seed, 4);
      identity.wiring = beekapoo::mixIdentity(seed, 5);
      std::cout << seed << '\t' << (mode == "baseline" ? beekapoo_names::name(catalogue, seed) : beekapoo_names::name(configuration, identity)) << '\n';
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
