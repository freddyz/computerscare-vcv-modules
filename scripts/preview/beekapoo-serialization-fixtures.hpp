#pragma once
// Test-only migration fixture. Do not change the production serializer until
// native copy/preset/selection commands explicitly request portable state.
inline void omitBeekContents(json_t* patch) {
  auto* modules = json_object_get(patch, "modules");
  for (size_t i = 0; i < json_array_size(modules); ++i) {
    auto* node = json_array_get(modules, i);
    if (beekapoo::isBeekPatchModule(node))
      json_object_del(json_object_get(node, "data"), "contents");
  }
}

inline void omitBeekArchiveContents(const std::string& path) {
  beekapoo::BeekPatchFile file(path);
  omitBeekContents(file.root);
  if (json_dump_file(file.root,
                    system::join(file.temporary.path, "patch.json").c_str(),
                    JSON_INDENT(2)))
    throw std::runtime_error("Could not write lean serialization fixture");
  system::archiveDirectory(path, file.temporary.path, 1);
}
