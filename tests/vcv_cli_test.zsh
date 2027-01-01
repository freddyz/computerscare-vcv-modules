# Run with zsh. All files, plugins, and the app are isolated fixtures.
set -eu
source scripts/vcv.zsh
root=$(mktemp -d /tmp/vcv-cli.XXXXXXXX)
trap '[[ $ZSH_SUBSHELL == 0 ]] && rm -rf "$root"' EXIT
VCVMON_RACK="$root/source/Rack"
VCVMON_APP="$root/Rack.app"
VCVMON_USER_DIR="$root/user data"
VCVMON_SDK="$root/no-sdk"
VCVMON_PAUSE="$root/pause"
export VCV_CONFIG_DIR="$root/config"
export VCVMON_CONTROL=should-not-be-inherited
uname () { print arm64 }
ps () {
  [[ "$1" == -axww ]] || return 1
  if [[ -s "$VCVMON_USER_DIR/log" ]]; then print -r -- "123 $VCVMON_APP/Contents/MacOS/Rack"; fi
}
_vcvmon_open_dist () {
  RACK_USER_DIR="$VCVMON_USER_DIR" "$VCVMON_APP/Contents/MacOS/Rack"
}
cd "$root"
active="$VCVMON_RACK/plugins"
installed="$VCVMON_USER_DIR/plugins-mac-arm64"
mkdir -p "$active/Fundamental" "$installed/Bogaudio" "$root/source/Other" "$VCV_CONFIG_DIR"
ln -s "$root/source/Other" "$active/manual"
print '{"slug":"Bogaudio"}' > "$installed/Bogaudio/plugin.json"
touch "$installed/Bogaudio/plugin.dylib"
print '[presets]\nsynthesis=["Bogaudio"]' > "$VCV_CONFIG_DIR/presets.toml"
vcv plugins on Bogaudio
[[ "$active/Bogaudio/plugin.dylib" -ef "$installed/Bogaudio/plugin.dylib" ]]
[[ $(_vcv_plugins complete off) == Bogaudio ]]
if vcv plugins off manual; then exit 1; fi
if vcv preset nonexistent; then exit 1; fi
[[ -L $active/Bogaudio ]]
vcv plugins off Bogaudio
[[ ! -L $active/Bogaudio && -f "$installed/Bogaudio/plugin.dylib" ]]
vcv preset synthesis
[[ -L $active/Bogaudio ]]
vcv plugins reset
[[ ! -L $active/Bogaudio && -L $active/manual && -d $active/Fundamental ]]
mkdir -p "$root/source/plugins/Bogaudio"
cp "$installed/Bogaudio/plugin.json" "$root/source/plugins/Bogaudio/"
printf 'all:\n\ttouch plugin.dylib\n' > "$root/source/plugins/Bogaudio/Makefile"
vcv plugins build Bogaudio
vcv plugins on Bogaudio
[[ "$active/Bogaudio/plugin.dylib" -ef "$root/source/plugins/Bogaudio/plugin.dylib" ]]
vcv preset minimal
# Clone a local fixture only on the explicit build command.
mkdir -p origin/plugins/Fixture
print '{"slug":"Fixture"}' > origin/plugins/Fixture/plugin.json
cp source/plugins/Bogaudio/Makefile origin/plugins/Fixture/
git -C origin init -q
git -C origin add .
git -C origin -c user.email=fixture@example.org -c user.name=fixture -c commit.gpgsign=false commit -qm fixture
print "[plugins.Fixture]\ngit = '$root/origin'\nsubdir = 'plugins/Fixture'" > "$VCV_CONFIG_DIR/plugins.toml"
if vcv plugins on Fixture; then exit 1; fi
[[ ! -d source/plugins/Fixture ]]
vcv plugins build Fixture
[[ -d source/plugins/Fixture/.git && ! -e source/Fixture ]]
vcv plugins on Fixture
[[ -f "$active/Fixture/plugin.dylib" ]]
vcv plugins reset
vcv pause
[[ -f $VCVMON_PAUSE ]]
vcv resume
[[ ! -f $VCVMON_PAUSE ]]
vcv rebuild
[[ $(<"$VCVMON_PAUSE.command") == rebuild ]]

mkdir -p "$VCVMON_APP/Contents/MacOS" "$root/computerscare"
cat > "$VCVMON_APP/Contents/MacOS/Rack" <<'RACK'
#!/bin/zsh
print -r -- "started:${VCVMON_CONTROL:-}" >> "$RACK_USER_DIR/log"
RACK
chmod +x "$VCVMON_APP/Contents/MacOS/Rack"
touch "$root/computerscare/plugin.dylib"
gh () {
  case $1 in
    api)
      case $2 in
        */latest) local version=2.4.5 cpu=universal ;;
        */tags/v2.4.3) local version=2.4.3 cpu=arm64 ;;
        *) return 1 ;;
      esac
      print -r -- "{\"tag_name\":\"v$version\",\"assets\":[{\"name\":\"computerscare-$version-mac-$cpu.vcvplugin\",\"digest\":${test_digest:-null}}]}"
      ;;
    release)
      [[ $2 == download && $4 == --repo && $6 == --pattern && $8 == --dir ]]
      print -r -- "{\"slug\":\"computerscare\",\"version\":\"${3#v}\"}" > "$root/computerscare/plugin.json"
      tar -cf "$9/$7" -C "$root" computerscare ;;
    *) return 1 ;;
  esac
}
# AppleScript can report -128 while Rack finishes quitting. Simulate both
# a real cancellation and a delayed exit without touching the installed app.
(
  ps () {
    [[ -f "$root/exited" ]] || print -r -- "123 $VCVMON_APP/Contents/MacOS/Rack"
  }
  _vcvmon_request_dist_quit () { print cancelled }
  sleep () { return 0 }
  if vcv dist latest > "$root/report" 2>&1; then exit 1; fi
  grep -q 'Rack quit cancelled' "$root/report"
  pending=("$installed"/computerscare-*.vcvplugin(N) "$installed"/.vcv-dist.*(N))
  [[ $#pending == 0 && ! -e "$VCVMON_USER_DIR/log" ]]
  ps () { return 1 }
  if _vcvmon_close_dist; then exit 1; fi
)
curl () {
  [[ "${argv[-1]}" == 'https://api.vcvrack.com/library/manifests?version=2' ]] || return 1
  print '{"manifests":{"computerscare":{"version":"2.4.3"}}}'
}
(
  sleep () { return 0 }
  _vcvmon_open_dist () { return 0 }
  if _vcvmon_launch_dist; then exit 1; fi
)
for version in 2.4.3 library latest; do
  if [[ $version == latest ]]; then
    ps () {
      [[ -f "$root/exited" && ! -s "$VCVMON_USER_DIR/log" ]] || print -r -- "123 $VCVMON_APP/Contents/MacOS/Rack"
    }
    _vcvmon_request_dist_quit () { print cancelled }
    sleep () { touch "$root/exited"; unfunction sleep; }
  fi
  vcv dist "$version" > "$root/report" 2>&1
  grep -q "vcv: opened Rack.app" "$root/report"
  [[ $(<"$VCVMON_USER_DIR/log") == started: ]]
  rm "$VCVMON_USER_DIR/log"
  [[ $(<"$VCVMON_PAUSE.command") == rebuild && ! -e "$VCVMON_PAUSE.status" ]]
  if [[ $version == latest ]]; then
    grep -q 'v2.4.5' "$root/report"
    [[ -f "$installed/computerscare-2.4.5-mac-universal.vcvplugin" ]]
  else
    [[ -f "$installed/computerscare-2.4.3-mac-arm64.vcvplugin" ]]
  fi
  rm "$installed"/computerscare-*.vcvplugin
done
test_digest='"sha256:incorrect"'
if vcv dist latest; then exit 1; fi
if vcv dist 9.9.9; then exit 1; fi
[[ ! -f "$VCVMON_USER_DIR/log" && -f "$installed/Bogaudio/plugin.dylib" ]]
print 'vcv plugins, presets, builds, watcher controls and release installation passed'
