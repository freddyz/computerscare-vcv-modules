#include <cassert>
#include <cstring>
#include <new>

#include "ModuleHistory.hpp"

// Rack's history header also initializes color constants.
NVGcolor nvgRGBA(unsigned char r, unsigned char g, unsigned char b,
                 unsigned char a) {
  NVGcolor c;
  c.r = r / 255.f;
  c.g = g / 255.f;
  c.b = b / 255.f;
  c.a = a / 255.f;
  return c;
}
NVGcolor nvgRGB(unsigned char r, unsigned char g, unsigned char b) {
  return nvgRGBA(r, g, b, 255);
}

// Match Rack's destructor without starting its engine or UI. The declaration
// and constructor come from the actual Rack headers used by the build.
namespace rack {
namespace history {
ModuleChange::~ModuleChange() {
  json_decref(oldModuleJ);
  json_decref(newModuleJ);
}
void ModuleChange::undo() {}
void ModuleChange::redo() {}
}  // namespace history
}  // namespace rack

int main() {
  using Action = computerscare::ModuleChange;
  alignas(Action) unsigned char storage[sizeof(Action)];
  for (int stage = 0; stage < 3; ++stage) {
    std::memset(storage, 0xa5, sizeof(storage));
    auto* action = new (storage) Action;
    assert(action->oldModuleJ == nullptr);
    assert(action->newModuleJ == nullptr);
    auto* before = json_object();
    auto* after = json_object();
    if (stage >= 1) action->oldModuleJ = json_incref(before);
    if (stage >= 2) {
      // New Subpatch replaces the new snapshot, initially unset. Later
      // replacements must still release an existing snapshot correctly.
      json_decref(action->newModuleJ);
      action->newModuleJ = json_incref(after);
      json_decref(action->newModuleJ);
      action->newModuleJ = json_incref(after);
      assert(after->refcount == 2);
    }
    action->~Action();
    assert(before->refcount == 1);
    assert(after->refcount == 1);
    json_decref(before);
    json_decref(after);
  }
}
