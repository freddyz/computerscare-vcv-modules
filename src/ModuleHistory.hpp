#pragma once

#include <history.hpp>

namespace computerscare {

// Released Rack SDKs leave these pointers uninitialized. Actions can be
// cancelled, or replace a snapshot, before both snapshots have been assigned.
struct ModuleChange : rack::history::ModuleChange {
  ModuleChange() {
    oldModuleJ = nullptr;
    newModuleJ = nullptr;
  }
};

}  // namespace computerscare
