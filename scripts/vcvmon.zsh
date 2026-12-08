# vcvmon - watch this repo, rebuild + run Rack on changes, with keyboard pause/resume.
# Source from ~/.zshrc, for example:
#   source ~/dev/computerscare-vcv-modules/scripts/vcvmon.zsh
#
# Modes: vcvmon (or vcvmon dev) uses the source checkout; vcvmon dist
# builds this plugin against the SDK and runs the installed Rack app.
#
# Optional overrides:
#   VCVMON_REPO=/path/to/plugin/repo
#   VCVMON_RACK=/path/to/VCV-Rack/Rack
#   VCVMON_DEV_LOG=/path/to/vcvmon.log (default: vcvmon.log in the Rack checkout)
#   VCVMON_PAUSE=/tmp/vcvmon.pause
#   VCVMON_SDK=/path/to/Rack-SDK
#   VCVMON_APP="/Applications/VCV Rack 2 Pro.app"
#   VCVMON_USER_DIR="$HOME/Library/Application Support/Rack2"

: ${VCVMON_PAUSE:=/tmp/vcvmon.pause}
: ${VCVMON_RACK:=$HOME/dev/VCV-Rack/Rack}
VCVMON_VERSION=toolbar-v6
: ${VCVMON_SDK:=$HOME/dev/VCV-Rack/Rack-SDK}
: ${VCVMON_APP:=/Applications/VCV Rack 2 Pro.app}
: ${VCVMON_USER_DIR:=${RACK_USER_DIR:-$HOME/Library/Application Support/Rack2}}

# full-width 3-line colored banner so state is visible through Rack's log spew
# usage: _vcvmon_banner <ansi-colors> <message>
_vcvmon_banner () {
	local colors=$1; shift
	local msg="$*"
	local cols=${COLUMNS:-80}
	local pad=$(( (cols - ${#msg}) / 2 ))
	(( pad < 0 )) && pad=0
	local blank line
	printf -v blank '%*s' $cols ''
	printf -v line '%*s%s' $pad '' "$msg"
	printf -v line '%-*s' $cols "$line"
	print -n -- "\e[${colors}m"
	print -r -- "$blank"
	print -r -- "$line"
	print -r -- "$blank"
	print -n -- "\e[0m"
}

_vcvmon_stamp () {
	find "$VCVMON_REPO" \
		\( -path "$VCVMON_REPO/.git" -o \
		   -path "$VCVMON_REPO/build" -o \
		   -path "$VCVMON_REPO/dist" -o \
		   -path "$VCVMON_REPO/scripts" \) -prune -o \
		\( -name '*.cpp' -o -name '*.hpp' -o -name '*.svg' -o -name 'plugin.json' -o -name 'Makefile' \) -print0 \
		| xargs -0 stat -f '%m %z %N' 2>/dev/null \
		| cksum
}

# Rack's `make plugins` also tries to build archives and installed binaries.
# Leave packages for Rack to extract on startup; only source trees need make.
_vcvmon_build_dev () {
	(
		cd "$VCVMON_RACK" || exit 1
		local plugin_dir
		for plugin_dir in plugins/*(N); do
			[[ -d "$plugin_dir" ]] || continue
			[[ -f "$plugin_dir/Makefile" || -f "$plugin_dir/makefile" || -f "$plugin_dir/GNUmakefile" ]] || continue
			make -C "$plugin_dir" || exit $?
		done
		make all
	)
}

_vcvmon_kill_tree () {
	local parent=$1
	local child
	for child in ${(f)"$(pgrep -P "$parent" 2>/dev/null)"}; do
		_vcvmon_kill_tree "$child"
	done
	print -r -- "$parent"
	kill "$parent" 2>/dev/null || true
}

# Track every PID signalled before its make/shell parent can exit. Waiting only
# for make leaves a slow Rack process orphaned and allows a second launch.
_vcvmon_pid_running () {
  local state=$(command ps -p "$1" -o stat= 2>/dev/null)
  [[ -n "$state" && "$state" != *Z* ]]
}
_vcvmon_stop_owned_tree () {
  local root=$1 force=${2:-0} pid attempt
  local -a pids remaining
  pids=(${(f)"$(_vcvmon_kill_tree "$root")"})
  for attempt in {1..50}; do
    remaining=()
    for pid in $pids; do _vcvmon_pid_running "$pid" && remaining+=("$pid"); done
    (( ${#remaining} == 0 )) && return 0
    sleep .1
  done
  if (( force )); then
    print -u2 "vcvmon: dev Rack did not exit after 5s; force-stopping owned PID(s): ${remaining[*]}"
    for pid in $remaining; do kill -KILL "$pid" 2>/dev/null || true; done
    for attempt in {1..50}; do
      local alive=0
      for pid in $remaining; do _vcvmon_pid_running "$pid" && alive=1; done
      (( ! alive )) && return 0
      sleep .1
    done
  fi
  print -u2 "vcvmon: owned Rack process is still exiting; refusing to launch another"
  return 1
}

vcvmon () {
	emulate -L zsh
	unsetopt BG_NICE
	setopt LOCAL_TRAPS
	local mode=${1:-dev}
	if (( $# > 1 )) || [[ "$mode" != dev && "$mode" != dist ]]; then
		print -u2 "Usage: vcvmon [dev|dist]"
		return 1
	fi
	if [[ -z "$VCVMON_REPO" ]]; then
		VCVMON_REPO=$PWD
	fi
	if [[ ! -f "$VCVMON_REPO/plugin.json" ]]; then
		print -u2 "vcvmon: set VCVMON_REPO or run vcvmon from the plugin repo root"
		return 1
	fi
	if [[ "$mode" == dev && ! -d "$VCVMON_RACK" ]]; then
		print -u2 "vcvmon: set VCVMON_RACK to your Rack source directory"
		return 1
	fi
	if [[ "$mode" == dist ]]; then
		if [[ ! -f "$VCVMON_SDK/plugin.mk" || ! -x "$VCVMON_APP/Contents/MacOS/Rack" ]]; then
			print -u2 "vcvmon: dist needs VCVMON_SDK and VCVMON_APP pointing to the SDK and installed Rack app"
			return 1
		fi
	fi
	# One watcher owns a control path. Kernel locks also recover after a crash.
	zmodload zsh/system || return 1
	local watcher_lock_fd
	touch "$VCVMON_PAUSE.lock" || return 1
	if ! zsystem flock -t 0 -f watcher_lock_fd "$VCVMON_PAUSE.lock"; then
		print -u2 "vcvmon: another watcher already owns $VCVMON_PAUSE"
		return 1
	fi
	local dev_log
	if [[ "$mode" == dev ]]; then
		dev_log=${VCVMON_DEV_LOG:-$VCVMON_RACK/vcvmon.log}
		dev_log=${dev_log:a}
		if ! : >> "$dev_log"; then
			print -u2 "vcvmon: cannot append to development log $dev_log"
			exec {watcher_lock_fd}>&-
			return 1
		fi
		print -r -- "vcvmon: development Rack log $dev_log"
	fi
	local quitting=0
	trap 'quitting=1' INT TERM HUP
	rm -f "$VCVMON_PAUSE" "$VCVMON_PAUSE.command"

	local key runner_pid=0 stamp next_stamp dirty=0 failed=0 command
	_vcvmon_status () {
		print -r -- "$1 $(date +%s)" > "$VCVMON_PAUSE.status.tmp"
		mv -f "$VCVMON_PAUSE.status.tmp" "$VCVMON_PAUSE.status"
	}
	local last_scan=0 now=0

	_vcvmon_dist_pids () {
		local pid executable
		while read -r pid executable; do
			[[ "$executable" == "$VCVMON_APP/Contents/MacOS/Rack" ]] && print -r -- "$pid"
		done < <(ps -ax -o pid= -o comm=)
		return 0
	}

	_vcvmon_close_dist () {
		local pids=$(_vcvmon_dist_pids) attempt
		[[ -z "$pids" ]] && return 0
		# Quit through the app so Rack can save its session. Never force-kill
		# an installed Rack that is waiting for a dialog.
		/usr/bin/osascript -e 'on run argv' \
			-e 'with timeout of 10 seconds' \
			-e 'tell application (item 1 of argv) to quit' \
			-e 'end timeout' -e 'end run' \
			"$VCVMON_APP" || return 1
		for attempt in {1..50}; do
			[[ -z "$(_vcvmon_dist_pids)" ]] && return 0
			sleep 0.2
		done
		print -u2 "vcvmon: Rack has not quit; close its dialog and press r to retry"
		return 1
	}

	_vcvmon_start_rack () {
		(( quitting )) && return 1
		if [[ "$mode" == dist ]]; then
			(cd "$VCVMON_APP/Contents/MacOS" && VCVMON_CONTROL="$VCVMON_PAUSE" RACK_USER_DIR="$VCVMON_USER_DIR" exec ./Rack) &!
			runner_pid=$!
			return
		fi
		printf '\n--- Rack development launch %s ---\n' "$(date '+%Y-%m-%d %H:%M:%S %z')" >> "$dev_log" || return 1
		(
			cd "$VCVMON_RACK" || exit 1
			# Release plugins link to /tmp/Rack2/libRack.dylib, but Rack -d
			# skips that temporary link. Resolve against this checkout instead.
			VCVMON_CONTROL="$VCVMON_PAUSE" \
				DYLD_LIBRARY_PATH="$VCVMON_RACK${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}" \
				exec ./Rack -d 2> >(tee -a -- "$dev_log" >&2)
		) &!
		runner_pid=$!
	}

	_vcvmon_stop_rack () {
		if [[ "$mode" == dist ]]; then
			(( runner_pid > 0 )) && _vcvmon_close_dist
			runner_pid=0
			return
		fi
		if (( runner_pid > 0 )) && kill -0 "$runner_pid" 2>/dev/null; then
			local parent_pid=$(command ps -p "$runner_pid" -o ppid= 2>/dev/null)
			parent_pid=${parent_pid//[[:space:]]/}
			if [[ "$parent_pid" != "$sysparams[pid]" ]]; then runner_pid=0; return 0; fi
			_vcvmon_stop_owned_tree "$runner_pid" "${1:-0}" || return 1
			wait "$runner_pid" 2>/dev/null
		fi
		runner_pid=0
	}

	_vcvmon_restart_rack () {
		local message="$*" build_stamp=$(_vcvmon_stamp)
		[[ -n "$message" ]] && _vcvmon_banner "1;30;42" "$message"
		_vcvmon_status building
		failed=0
		if [[ "$mode" == dist ]]; then
			local arch package plugins_dir
			case $(uname -m) in
				arm64) arch=arm64 ;;
				x86_64) arch=x64 ;;
				*) print -u2 "vcvmon: unsupported Mac architecture"; return 1 ;;
			esac
			if ! (cd "$VCVMON_REPO" && make RACK_DIR="$VCVMON_SDK" dist); then
				_vcvmon_banner "1;97;41" "VCVMON BUILD FAILED - Rack left running   [r] retry"
				failed=1; dirty=0; _vcvmon_status failed
				return 1
			fi
			local packages=("$VCVMON_REPO"/dist/*-mac-$arch.vcvplugin(N))
			if (( ${#packages} != 1 )); then
				print -u2 "vcvmon: expected one dist package for mac-$arch"
				failed=1; dirty=0; _vcvmon_status failed
				return 1
			fi
			package=$packages[1]
			_vcvmon_close_dist || { failed=1; dirty=0; _vcvmon_status failed; return 1; }
			runner_pid=0
			plugins_dir="$VCVMON_USER_DIR/plugins-mac-$arch"
			if ! mkdir -p "$plugins_dir" || ! cp -f "$package" "$plugins_dir/"; then
				print -u2 "vcvmon: install failed"
				_vcvmon_start_rack
				failed=1; dirty=0; _vcvmon_status failed
				return 1
			fi
		else
			if ! _vcvmon_build_dev; then
				failed=1; dirty=0; _vcvmon_status failed
				_vcvmon_banner "1;97;41" "VCVMON BUILD FAILED - Rack left running   [r] retry"
				return 1
			fi
			# Dev rebuilds must also clean up a stuck owned Rack, just like Ctrl+C.
			_vcvmon_stop_rack 1 || { failed=1; dirty=0; _vcvmon_status failed; return 1; }
		fi
		_vcvmon_start_rack || { failed=1; dirty=0; _vcvmon_status failed; return 1; }
		stamp=$build_stamp
		dirty=0
		if [[ -f "$VCVMON_PAUSE" ]]; then _vcvmon_status paused; else _vcvmon_status watching; fi
	}

	_vcvmon_banner "1;30;42" "VCVMON $VCVMON_VERSION $mode RUNNING   [space] pause/resume   [r] rebuild   [q] quit"
	{
		stamp=$(_vcvmon_stamp)
		_vcvmon_restart_rack "VCVMON $mode - building + launching Rack" || true
		while (( ! quitting )); do
			command=""
			if read -t 0.5 -sk1 key; then
				case $key in
					' ') command=toggle ;;
					r|R) command=rebuild ;;
					q|Q) break ;;
				esac
			fi
			(( quitting )) && break
			if [[ -f "$VCVMON_PAUSE.command" ]]; then
				command=$(<"$VCVMON_PAUSE.command")
				rm -f "$VCVMON_PAUSE.command"
			fi
			if [[ "$command" == toggle ]]; then
				if [[ -f "$VCVMON_PAUSE" ]]; then command=resume; else command=pause; fi
			fi
			case "$command" in
				pause) touch "$VCVMON_PAUSE"; _vcvmon_banner "1;30;43" "VCVMON PAUSED" ;;
				resume) rm -f "$VCVMON_PAUSE"; _vcvmon_banner "1;30;42" "VCVMON RUNNING" ;;
				rebuild)
					_vcvmon_restart_rack "VCVMON REBUILD" || true
					;;
			esac

			now=$(date +%s)
			if (( now != last_scan )); then
				last_scan=$now
				next_stamp=$(_vcvmon_stamp)
				if [[ "$next_stamp" != "$stamp" ]]; then
					stamp="$next_stamp"
					dirty=1
				fi
			fi
			# Also handles the pause file being removed by another terminal/UI.
			if (( dirty )) && [[ ! -f "$VCVMON_PAUSE" ]]; then
				_vcvmon_restart_rack "VCVMON RUNNING - rebuilding queued changes" || true
			fi
			if [[ -f "$VCVMON_PAUSE" ]]; then
				if (( dirty )); then _vcvmon_status queued; else _vcvmon_status paused; fi
			elif (( failed )); then
				_vcvmon_status failed
			else
				_vcvmon_status watching
			fi
		done
	} always {
		trap '' INT TERM HUP
		_vcvmon_stop_rack 1 || true
		rm -f "$VCVMON_PAUSE" "$VCVMON_PAUSE.command"
		zsystem flock -u "$watcher_lock_fd"
		_vcvmon_status stopped
		_vcvmon_banner "1;97;41" "VCVMON STOPPED"
	}
}

# still usable from other terminals (or by an agent)
alias vcvpause='touch $VCVMON_PAUSE; echo "vcvmon paused"'
alias vcvresume='rm -f $VCVMON_PAUSE; echo "vcvmon resumed"'
