set -eu
source scripts/vcvmon.zsh
local_root=$(mktemp -d /tmp/vcvmon-test.XXXXXX)
trap '[[ $ZSH_SUBSHELL == 0 ]] && rm -rf "$local_root"' EXIT
mkdir -p "$local_root/repo" "$local_root/sdk" "$local_root/dev" "$local_root/Rack.app/Contents/MacOS"
print '{}' > "$local_root/repo/plugin.json"
print '' > "$local_root/sdk/plugin.mk"
print '#!/bin/zsh\nprint "launched:$VCVMON_CONTROL" >> "$VCVMON_TEST_LOG"' > "$local_root/Rack.app/Contents/MacOS/Rack"
chmod +x "$local_root/Rack.app/Contents/MacOS/Rack"
cp "$local_root/Rack.app/Contents/MacOS/Rack" "$local_root/dev/Rack"
print '[[ "$PWD" -ef "${0:A:h}" && "$*" == -d ]] || exit 1' >> "$local_root/dev/Rack"
print 'print -u2 "development Rack message"' >> "$local_root/dev/Rack"
export VCVMON_TEST_LOG="$local_root/log"
VCVMON_REPO="$local_root/repo"
VCVMON_RACK="$local_root/dev"
VCVMON_SDK="$local_root/sdk"
VCVMON_APP="$local_root/Rack.app"
VCVMON_USER_DIR="$local_root/user"
VCVMON_PAUSE="$local_root/pause"
make () {
  print -r -- "$PWD $*" >> "$local_root/make-log"
  [[ ${fail_build:-0} == 1 ]] && return 1
  [[ -n ${fail_plugin:-} && "$*" == "-C $fail_plugin" ]] && return 1
  [[ "$*" == run ]] && print -r -- "launched:$VCVMON_CONTROL" >> "$local_root/log"
  if [[ "$*" == *dist* ]]; then
    mkdir -p "$VCVMON_REPO/dist"
    print package > "$VCVMON_REPO/dist/computerscare-1-mac-arm64.vcvplugin"
  fi
  return 0
}
uname () { print arm64; }
ps () {
  [[ "$1" == -axww ]] || return 1
  if [[ -s "$VCVMON_TEST_LOG" ]]; then print -r -- "123 $VCVMON_APP/Contents/MacOS/Rack"; fi
}
_vcvmon_open_dist () {
  RACK_USER_DIR="$VCVMON_USER_DIR" "$VCVMON_APP/Contents/MacOS/Rack"
}
read () {
  if [[ "$*" == *-sk1* ]]; then sleep .2;key=q;return 0;fi
  builtin read "$@"
}
# Packages and already-installed plugins are valid alongside source checkouts.
# Include spaces and a symlink, as in a normal development Rack installation.
mkdir -p "$VCVMON_RACK/plugins/ASource" "$VCVMON_RACK/plugins/B source" "$local_root/linked" "$VCVMON_RACK/plugins/Prebuilt"
touch "$VCVMON_RACK/plugins/ASource/Makefile" "$VCVMON_RACK/plugins/B source/GNUmakefile" "$local_root/linked/makefile"
ln -s "$local_root/linked" "$VCVMON_RACK/plugins/CLinked"
touch "$VCVMON_RACK/plugins/Prebuilt/plugin.dylib" "$VCVMON_RACK/plugins/Spunoza-mac-arm64.vcvplugin" "$VCVMON_RACK/plugins/README"
_vcvmon_build_dev
expected=$(printf '%s\n' "$VCVMON_RACK -C plugins/ASource" "$VCVMON_RACK -C plugins/B source" "$VCVMON_RACK -C plugins/CLinked" "$VCVMON_RACK all")
[[ $(<"$local_root/make-log") == "$expected" ]]
[[ -f "$VCVMON_RACK/plugins/Spunoza-mac-arm64.vcvplugin" ]]
rm "$local_root/make-log"
fail_plugin=plugins/ASource
if _vcvmon_build_dev; then exit 1; fi
[[ $(<"$local_root/make-log") == "$VCVMON_RACK -C plugins/ASource" ]]
unset fail_plugin
rm "$local_root/make-log"
vcvmon dist > "$local_root/dist-log" 2>&1
[[ -f "$VCVMON_USER_DIR/plugins-mac-arm64/computerscare-1-mac-arm64.vcvplugin" ]]
for attempt in {1..50}; do [[ -s "$local_root/log" ]] && break; sleep .05; done
[[ $(<"$local_root/log") == 'launched:' ]]
[[ ! -e "$VCVMON_PAUSE.status" && ! -e "$VCVMON_PAUSE.lock" ]]
[[ $(cat "$local_root/make-log") == *"RACK_DIR=$VCVMON_SDK dist"* ]]
rm "$local_root/log" "$local_root/make-log"
fail_build=1
if vcv dist > "$local_root/fail-log" 2>&1; then exit 1; fi
[[ ! -f "$local_root/log" ]]
[[ $(cat "$local_root/fail-log") == *'BUILD FAILED'* ]]
if vcv dev --once; then exit 1; fi
[[ ! -e "$VCVMON_RACK/vcvmon.log" ]]
fail_build=0
rm "$local_root/make-log"
# A one-shot launch must ignore even an inherited watcher control path.
export VCVMON_CONTROL=stale
VCVMON_DEV_LOG="$local_root/one shot.log"
if vcv dev --once extra 2>/dev/null || vcv open extra 2>/dev/null; then exit 1; fi
if VCVMON_RACK="$local_root/missing" vcv open 2>/dev/null; then exit 1; fi
vcv open
[[ ! -e "$local_root/make-log" ]]
vcv dev --once
[[ $(<"$local_root/make-log") == "$expected" ]]
for attempt in {1..50}; do
  [[ $(rg -c '^development Rack message$' "$VCVMON_DEV_LOG") == 2 ]] && break
  sleep .05
done
[[ $(rg -c '^development Rack message$' "$VCVMON_DEV_LOG") == 2 ]]
[[ $(<"$local_root/log") == $'launched:\nlaunched:' ]]
[[ ! -e "$VCVMON_PAUSE.lock" && ! -e "$VCVMON_PAUSE.status" ]]
[[ "$VCVMON_CONTROL" == stale ]]
unset VCVMON_CONTROL VCVMON_DEV_LOG
rm "$local_root/log" "$local_root/make-log"
print 'vcv open and dev --once launch dev Rack without watcher state; build and argument checks passed'
vcv dev > "$local_root/dev-log" 2>&1
sleep .1
[[ $(cat "$local_root/make-log") == "$expected" ]]
[[ $(cat "$local_root/log") == *"launched:$VCVMON_PAUSE"* ]]
[[ $(<"$local_root/dev-log") == *'development Rack message'* ]]
[[ $(<"$VCVMON_RACK/vcvmon.log") == *'development Rack message'* ]]
if vcvmon invalid > /dev/null 2>&1; then exit 1;fi
vcvmon > "$local_root/default-log" 2>&1
[[ $(rg -c '^--- Rack development launch ' "$VCVMON_RACK/vcvmon.log") == 2 ]]
[[ $(rg -c '^development Rack message$' "$VCVMON_RACK/vcvmon.log") == 2 ]]
if vcvmon dev extra > /dev/null 2>&1; then exit 1;fi
# Exercise Rack toolbar commands and external pause-file resume with fake
# source changes. No real Rack, build or plugin installation is involved.
rm -f "$local_root/make-log" "$local_root/log"
source_revision=0
test_step=0
_vcvmon_stamp () { print "revision-$source_revision"; }
date () { print $((1000 + test_step)); }
read () {
  if [[ "$*" != *-sk1* ]]; then builtin read "$@"; return; fi
  (( ++test_step ))
  sleep .05
  case $test_step in
    1) print pause > "$VCVMON_PAUSE.command" ;;
    2) [[ $(<"$VCVMON_PAUSE.status") == paused* ]] || exit 20
       source_revision=1 ;;
    3) [[ $(<"$VCVMON_PAUSE.status") == queued* ]] || exit 21
       rm -f "$VCVMON_PAUSE" ;;
    4) [[ $(<"$VCVMON_PAUSE.status") == watching* ]] || exit 22
       print rebuild > "$VCVMON_PAUSE.command" ;;
    5) print pause > "$VCVMON_PAUSE.command" ;;
    6) [[ $(<"$VCVMON_PAUSE.status") == paused* ]] || exit 23
       print resume > "$VCVMON_PAUSE.command" ;;
    7) [[ $(<"$VCVMON_PAUSE.status") == watching* ]] || exit 24
       fail_build=1; print rebuild > "$VCVMON_PAUSE.command" ;;
    8) [[ $(<"$VCVMON_PAUSE.status") == failed* ]] || exit 25
       fail_build=0; print rebuild > "$VCVMON_PAUSE.command" ;;
    9) [[ $(<"$VCVMON_PAUSE.status") == watching* ]] || exit 26
       print pause > "$VCVMON_PAUSE.command" ;;
    10) print rebuild > "$VCVMON_PAUSE.command" ;;
    11) [[ -f "$VCVMON_PAUSE" && $(<"$VCVMON_PAUSE.status") == paused* ]] || exit 27
        key=r; return 0 ;;
    12) [[ -f "$VCVMON_PAUSE" && $(<"$VCVMON_PAUSE.status") == paused* ]] || exit 28
        key=q; return 0 ;;
    *) exit 30 ;;
  esac
  return 1
}
VCVMON_DEV_LOG="$local_root/override log.txt"
vcvmon dev > "$local_root/commands-log" 2>&1
[[ $test_step == 12 ]]
[[ $(<"$VCVMON_PAUSE.status") == stopped* ]]
[[ ! -f "$VCVMON_PAUSE.command" && ! -f "$VCVMON_PAUSE" ]]
[[ $(<"$local_root/log") == *"launched:$VCVMON_PAUSE"* ]]
[[ $(rg -c "^$VCVMON_RACK all$" "$local_root/make-log") == 6 ]]
[[ $(rg -c 'plugins/ASource' "$local_root/make-log") == 7 ]]
[[ $(rg -c '^development Rack message$' "$VCVMON_DEV_LOG") == 6 ]]
print 'vcvmon source/binary plugins, modes, toolbar commands, external resume, retry, and cleanup tests passed'
