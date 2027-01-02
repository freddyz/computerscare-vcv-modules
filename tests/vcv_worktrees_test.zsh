# Exercise the real Git registry and CLI using only temporary checkouts and Rack.
set -eu
source scripts/vcvmon.zsh
root=$(mktemp -d)
root=${root:A}
trap '[[ $ZSH_SUBSHELL == 0 ]] && rm -rf "$root"' EXIT
VCVMON_REPO="$root/main"
VCVMON_RACK="$root/Rack"
VCVMON_PAUSE="$root/control"
VCVMON_DEV_LOG="$root/dev.log"
feature="$root/work trees/alpha"
profiles="$root/vcv-rack-data"
open () { print -r -- "$1"; }
mkdir -p "$VCVMON_REPO/scripts" "$VCVMON_RACK/plugins/Other" "$root/work trees"
print '{}' > "$VCVMON_REPO/plugin.json"
print '#!/bin/sh\npwd' > "$VCVMON_REPO/scripts/dev.sh"
chmod +x "$VCVMON_REPO/scripts/dev.sh"
git -C "$VCVMON_REPO" init -q -b trunk
git -C "$VCVMON_REPO" add .
git -C "$VCVMON_REPO" -c user.name=test -c user.email=test@example.org commit -qm fixture
git -C "$VCVMON_REPO" worktree add -qb topic/one "$feature"
ln -s "$VCVMON_REPO" "$VCVMON_RACK/plugins/computerscare"
print '#!/bin/zsh\nprint -r -- "$VCVMON_BRANCH|$VCVMON_WORKTREE" >> "$VCVMON_RACK/identity"\nprint -r -- "$*" >> "$VCVMON_RACK/starts"' > "$VCVMON_RACK/Rack"
chmod +x "$VCVMON_RACK/Rack"
export VCVMON_RACK

[[ $(vcv worktrees) == *topic/one* ]]
[[ $(cd "$feature/scripts" && vcv check) == "$feature" ]]
[[ $(cd "$root" && vcv build) == "$VCVMON_REPO" ]]
[[ $(_vcv_tree "$VCVMON_REPO" alpha) == "$feature" ]]
if vcv dev use topic/one 2>/dev/null; then exit 1; fi
if vcv dev use "$feature" 2>/dev/null; then exit 1; fi
[[ $(vcv data) == "$profiles/main" ]]
[[ $(vcv patches alpha) == "$profiles/alpha/patches" ]]
if vcv data invalid 2>/dev/null; then exit 1; fi
vcv dev use main
[[ $(vcv status) == *"Next launch: $root/main"* ]]
make () {
  if [[ $1 == -C ]]; then
    print -r -- "$2" >> "$root/builds"
    [[ ! -e "$2/fail" ]] || return 1
  fi
  return 0
}

step=0
read () {
  if [[ "$*" != *-sk1* ]]; then builtin read "$@"; return; fi
  (( ++step ))
  # The fake process starts asynchronously. Wait for the expected launch.
  local attempts=0 expected=2
  [[ $step == 1 ]] && expected=1
  [[ $step == 4 ]] && expected=3
  until [[ -s "$VCVMON_RACK/starts" && $(wc -l < "$VCVMON_RACK/starts") -ge $expected ]]; do
    (( ++attempts < 100 )) || exit 1
    sleep .02
  done
  case $step in
    1)
      [[ $(<"$root/builds") == "$root/main" ]] || exit 1
      if vcv dev use "$root" 2>/dev/null; then exit 1; fi
      vcv pause
      (vcv dev use alpha) || exit 1
      if (vcv dev use main) 2>/dev/null; then exit 1; fi
      ;;
    2)
      [[ $(vcv status) == *"Repo: $feature"* && -f "$VCVMON_PAUSE" ]] || exit 1
      [[ $(tail -1 "$root/builds") == "$feature" ]] || exit 1
      [[ $(tail -1 "$VCVMON_RACK/starts") == "-d -u $profiles/alpha" ]] || exit 1
      [[ "$profiles/alpha/plugins/computerscare" -ef "$feature" ]] || exit 1
      [[ "$profiles/alpha/plugins/Other" -ef "$VCVMON_RACK/plugins/Other" ]] || exit 1
      [[ "$VCVMON_RACK/plugins/computerscare" -ef "$root/main" ]] || exit 1
      local before=$(_vcvmon_stamp)
      touch "$root/main/inactive.cpp"
      [[ $(_vcvmon_stamp) == "$before" ]] || exit 1
      touch "$feature/active.cpp"
      [[ $(_vcvmon_stamp) != "$before" ]] || exit 1
      [[ $(vcv data) == "$profiles/alpha" ]] || exit 1
      [[ $(vcv patches main) == "$profiles/main/patches" ]] || exit 1
      [[ "$profiles/main/plugins/computerscare" -ef "$root/main" ]] || exit 1
      touch "$root/main/fail"
      (vcv dev use main) || exit 1
      ;;
    3)
      [[ $(vcv status) == *"Repo: $feature"* ]] || exit 1
      [[ $(wc -l < "$VCVMON_RACK/starts") -eq 2 ]] || exit 1
      rm "$root/main/fail"
      (vcv dev use main) || exit 1
      ;;
    4)
      [[ $(<"$VCVMON_PAUSE.active") == "$root/main" ]] || exit 1
      [[ $(tail -1 "$VCVMON_RACK/starts") == "-d -u $profiles/main" ]] || exit 1
      key=q
      return 0
      ;;
  esac
  return 1
}
vcv dev
[[ ! -e "$VCVMON_PAUSE.active" && ! -e "$VCVMON_PAUSE.use" ]]
# Selecting while stopped must start the requested checkout directly.
git -C "$feature" switch -qc bravo
if vcv dev use bravo 2>/dev/null; then exit 1; fi
vcv dev use alpha
[[ $(vcv patches) == "$profiles/alpha/patches" ]]
[[ $(vcv status) == *"Next launch: $feature"* ]]
read () {
  if [[ "$*" != *-sk1* ]]; then builtin read "$@"; return; fi
  local attempts=0
  until [[ $(wc -l < "$VCVMON_RACK/starts") -ge 4 ]]; do
    (( ++attempts < 100 )) || exit 1
    sleep .02
  done
  [[ $(<"$VCVMON_PAUSE.active") == "$feature" ]] || exit 1
  [[ $(tail -1 "$VCVMON_RACK/identity") == "bravo|alpha" ]] || exit 1
  [[ $(tail -1 "$VCVMON_RACK/starts") == "-d -u $profiles/alpha" ]] || exit 1
  key=q
  return 0
}
vcv dev
[[ ! -e "$VCVMON_PAUSE.next" ]]
print 'Worktree CLI, isolated launch, failed switch and return to primary passed'
