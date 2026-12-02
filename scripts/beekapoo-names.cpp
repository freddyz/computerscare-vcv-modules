// Small standalone driver. Uses Jansson and the same C++ generator as Beek.
#include <iostream>
#include <stdexcept>

#include "Beekapoo/generation/BeekapooNameJson.hpp"

int main(int argc, char** argv) {
  try {
    if (argc != 4) throw std::runtime_error("Usage: names vocabulary.json count first-seed");
    unsigned long long count = std::stoull(argv[2]);
    unsigned long long first = std::stoull(argv[3], nullptr, 0);
    if (first > UINT32_MAX || count > uint64_t(UINT32_MAX) + 1 - first)
      throw std::runtime_error("Seeds must fit in the existing 32-bit naming seed");
    json_error_t error;
    auto* data = json_load_file(argv[1], 0, &error);
    if (!data) throw std::runtime_error(error.text);
    auto catalogue = beekapoo_names::catalogueFromJson(data);
    json_decref(data);
    for (uint64_t i = 0; i < count; ++i) {
      unsigned seed = unsigned(first + i);
      std::cout << seed << '\t' << beekapoo_names::name(catalogue, seed) << '\n';
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
