#include <cassert>
#include <cstdio>

#include "Settings/VersionTree.hpp"
int main() {
  using namespace cssettings;
  for (const auto& sep : separators()) {
    auto child = "song" + sep + "003-dub" + sep + "012";
    assert(parentStem(child) == "song" + sep + "003-dub");
    assert(family(child) == "song");
  }
  assert(family("patchx3-dog5") == "patchx");
  assert(family("patchx3-dog5-pigfox10") == "patchx");
  assert(family("hand-named7") == "hand-named");
  assert(family("my-project009-Blue5-nightfall2")=="my-project");
  assert(family("patch-fox3")=="patch-fox");
  assert(family("patch-fox3", {"patch"})=="patch");
  assert(!hasRelatedPatch("take", {"take","taken","takeoff2"}));
  assert(hasRelatedPatch("take", {"take","take-blue"}));
  assert(!hasRelatedPatch("take-blue", {"take-blue","take-red"}));
  assert(hasRelatedPatch("take-blue", {"take","take-blue","take-red"}));
  assert(!hasRelatedPatch("123", {"123","456"}));
  for (const auto& sep : separators()) {
    assert(hasRelatedPatch("song"+sep+"001", {"song"+sep+"002-dub"}));
    assert(!hasRelatedPatch("song"+sep+"001", {"songs"+sep+"002"}));
  }
  VersionTree custom;
  custom.known={"patch"};
  auto* nested=custom.add("patch-morning3-nightfall2");
  assert(nested->parent->stem=="patch-morning3-nightfall");
  assert(nested->parent->parent->stem=="patch-morning3");
  assert(custom.root->stem=="patch");
  VersionTree tree;
  auto add = [&](const char* name) {
    auto* v = tree.add(name);
    v->path = v->stem + ".vcv";
    return v;
  };
  auto* current = add("patchx3-dog5");
  auto* later = add("patchx3-dog10");
  auto* early = add("patchx3-dog2");
  auto* sibling = add("patchx3-fox");
  auto* cousin = add("patchx3-fox2");
  auto* base = add("patchx");
  auto* parent = add("patchx3");
  later->modified = 10;
  tree.prepare(current);
  auto* group = current->parent;
  assert(group->path.empty() && group->parent == parent);
  assert(tree.root == base && parent->expanded && group->expanded &&
         !sibling->expanded);
  auto rows = tree.list(false, "");
  assert(rows.size() == 7 && rows[3] == early && rows[4] == current &&
         rows[5] == later);
  assert(tree.list(true, "").front() == later);
  assert(tree.list(true, "").size() == 7);
  assert(tree.list(false, "FOX2").front() == cousin);
  current->created = 20;
  early->created = 40;
  later->created = 30;
  sibling->created = 15;
  DateOrder newest(DateColumn::Created), oldest(DateColumn::Created, true);
  assert(tree.list(true, "", newest).front() == early);
  assert(tree.list(true, "", oldest).front() == sibling);
  assert(tree.list(true, "", oldest).back()->created == 0);
  assert(tree.list(false, "dog", oldest).front() == current);
  auto sorted = tree.list(false, "", newest);
  assert(sorted[2] == sibling && sorted[3] == group && sorted[4] == early &&
         sorted[5] == later && sorted[6] == current);
  assert(tree.list(false, "", oldest)[4] == current);
  assert(tree.list(false, "", DateOrder(DateColumn::Modified))[3] == later);
  assert(tree.list(false, "") == rows);
  later->created = early->created;
  assert(tree.list(false, "", newest)[4] == early);
  group->expanded = false;
  assert(tree.list(false, "").size() == 4);
  std::puts(
      "Version tree families, numeric order, missing ancestors, collapse and "
      "search passed");
}
