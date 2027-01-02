# vcvmon - watch this repo, rebuild + run Rack on changes, with keyboard pause/resume.
# Source from ~/.zshrc, for example:
#   source ~/dev/vcv/computerscare-vcv-modules/scripts/vcvmon.zsh
#
# vcv dev watches the source checkout. vcv dist installs once and returns.
#
# Optional overrides:
#   VCVMON_REPO=/path/to/plugin/repo
#   VCVMON_RACK=/path/to/vcv/Rack
#   VCVMON_DEV_LOG=/path/to/vcvmon.log (default: vcvmon.log in the Rack checkout)
#   VCVMON_PAUSE=/tmp/vcvmon.pause
#   VCVMON_SDK=/path/to/Rack-SDK
#   VCVMON_APP="/Applications/VCV Rack 2 Pro.app"
#   VCVMON_USER_DIR="$HOME/Library/Application Support/Rack2"

: ${VCVMON_PAUSE:=/tmp/vcvmon.pause}
: ${VCV_ROOT:=$HOME/dev/vcv}
: ${VCVMON_RACK:=$VCV_ROOT/Rack}
VCVMON_VERSION=worktrees-v3
: ${VCVMON_REPO:=${${(%):-%x}:A:h:h}}
: ${VCVMON_SDK:=$VCV_ROOT/Rack-SDK}
: ${VCVMON_APP:=/Applications/VCV Rack 2 Pro.app}
: ${VCVMON_USER_DIR:=${RACK_USER_DIR:-$HOME/Library/Application Support/Rack2}}

# Re-sourcing in an existing terminal can retain pre-move symlink paths.
VCVMON_REPO=${VCVMON_REPO:A}
VCVMON_RACK=${VCVMON_RACK:A}
VCVMON_SDK=${VCVMON_SDK:A}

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
		   -path "$VCVMON_REPO/.vcv-rack" -o \
		   -path "$VCVMON_REPO/build" -o \
		   -path "$VCVMON_REPO/dist" -o \
		   -path "$VCVMON_REPO/scripts" \) -prune -o \
		\( -name '*.cpp' -o -name '*.hpp' -o -name '*.svg' -o -name 'plugin.json' -o -name 'Makefile' \) -print0 \
		| xargs -0 stat -f '%m %z %N' 2>/dev/null \
		| cksum
	git -C "$VCVMON_REPO" symbolic-ref --short -q HEAD 2>/dev/null || true
}

# Rack's `make plugins` also tries to build archives and installed binaries.
# Leave packages for Rack to extract on startup; only source trees need make.
_vcvmon_build_dev () {
	(
		cd "$VCVMON_RACK" || exit 1
		local plugin_dir
		for plugin_dir in plugins/*(N); do
			[[ -d "$plugin_dir" ]] || continue
			if [[ -n ${main_link:-} && "$plugin_dir" -ef "$main_link" ]]; then
				make -C "$VCVMON_REPO" RACK_DIR="$VCVMON_RACK" || exit $?
				continue
			fi
			[[ -f "$plugin_dir/Makefile" || -f "$plugin_dir/makefile" || -f "$plugin_dir/GNUmakefile" ]] || continue
			if [[ ${plugin_dir:A} == ${VCVMON_RACK:A:h}/plugins/* ||
			      ( -L ".vcv-links/${plugin_dir:t}" && "$plugin_dir" -ef ".vcv-links/${plugin_dir:t}" ) ]]; then
				# Never run a Makefile from an installed binary package.
				[[ ${plugin_dir:A} == ${VCVMON_USER_DIR:A}/plugins-mac-*/* ]] && continue
				make -C "$plugin_dir" RACK_DIR="$VCVMON_RACK" || exit $?
			else
				make -C "$plugin_dir" || exit $?
			fi
		done
		make all || exit $?
		if [[ -n ${tree_user:-} ]]; then
			_vcv_tree_plugins "$tree_user" "$VCVMON_REPO" "$main_link" || exit 1
		fi
	)
}

# Called only in a child shell. Release plugins need the checkout's libRack
# because Rack -d skips the temporary /tmp/Rack2 link.
_vcv_exec_dev () {
	cd "$VCVMON_RACK" || exit 1
	export DYLD_LIBRARY_PATH="$VCVMON_RACK${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
	local -a args=(-d)
	[[ -n ${1:-} ]] && args+=(-u "$1")
	exec ./Rack "${args[@]}"
}

_vcv_open_dev () {
	emulate -L zsh
	unsetopt BG_NICE
	if [[ ! -x "$VCVMON_RACK/Rack" || ! -f "$VCVMON_RACK/Rack" ]]; then
		print -u2 "vcv: missing executable $VCVMON_RACK/Rack. Try vcv dev --once."
		return 1
	fi
	local profile="" plugin primary
	primary=$(_vcv_tree "$VCVMON_REPO" main) || primary=$VCVMON_REPO
	for plugin in "$VCVMON_RACK"/plugins/*(N-/); do
		[[ "$plugin" -ef "$primary" ]] || continue
		profile=$(_vcv_profile main) || return 1
		_vcv_tree_plugins "$profile" "$primary" "$plugin" || return 1
		break
	done
	local log=${VCVMON_DEV_LOG:-$VCVMON_RACK/vcvmon.log}
	printf '\n--- Rack development launch %s ---\n' "$(date '+%Y-%m-%d %H:%M:%S %z')" >> "$log" || return 1
	(
		unset VCVMON_CONTROL
		_vcv_exec_dev "$profile"
	) </dev/null >> "$log" 2>&1 &!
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

_vcvmon_dev () {
	emulate -L zsh
	unsetopt BG_NICE
	setopt LOCAL_TRAPS
	if [[ ! -f "$VCVMON_REPO/plugin.json" ]]; then
		print -u2 "vcvmon: set VCVMON_REPO or run vcvmon from the plugin repo root"
		return 1
	fi
	if [[ ! -d "$VCVMON_RACK" ]]; then
		print -u2 "vcvmon: set VCVMON_RACK to your Rack source directory"
		return 1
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
	dev_log=${VCVMON_DEV_LOG:-$VCVMON_RACK/vcvmon.log}
	dev_log=${dev_log:a}
	if ! : >> "$dev_log"; then
		print -u2 "vcvmon: cannot append to development log $dev_log"
		exec {watcher_lock_fd}>&-
		return 1
	fi
	print -r -- "vcvmon: development Rack log $dev_log"
	local main_repo main_link="" tree_user="" plugin slot=main
	main_repo=$(_vcv_tree "$VCVMON_REPO" main) || main_repo=$VCVMON_REPO
	local VCVMON_REPO=$main_repo
	for plugin in "$VCVMON_RACK"/plugins/*(N-/); do
		if [[ "$plugin" -ef "$main_repo" ]]; then main_link=$plugin; break; fi
	done
	if [[ -e "$main_repo/.git" && -z $main_link ]]; then
		print -u2 "vcvmon: expected a plugin link to $main_repo under $VCVMON_RACK/plugins"
		zsystem flock -u "$watcher_lock_fd"
		return 1
	fi
	if [[ -f "$VCVMON_PAUSE.next" ]]; then
		local selected=$(<"$VCVMON_PAUSE.next")
		rm -f "$VCVMON_PAUSE.next"
		if [[ -z $main_link ]] || ! VCVMON_REPO=$(_vcv_tree "$main_repo" "$selected"); then
			print -u2 "vcvmon: selected worktree unavailable: $selected"
			zsystem flock -u "$watcher_lock_fd"
			return 1
		fi
		[[ $VCVMON_REPO == "$main_repo" ]] || slot=${VCVMON_REPO:t}
	fi
	if [[ -n $main_link ]]; then
		tree_user=$(_vcv_profile "$slot") || { zsystem flock -u "$watcher_lock_fd"; return 1; }
	fi
	local quitting=0
	trap 'quitting=1' INT TERM HUP
	rm -f "$VCVMON_PAUSE" "$VCVMON_PAUSE.command" "$VCVMON_PAUSE.use" "$VCVMON_PAUSE.active"

	local key runner_pid=0 stamp next_stamp dirty=0 failed=0 command
	_vcvmon_status () {
		print -r -- "$1 $(date +%s)" > "$VCVMON_PAUSE.status.tmp"
		mv -f "$VCVMON_PAUSE.status.tmp" "$VCVMON_PAUSE.status"
	}
	local last_scan=0 now=0

	_vcvmon_start_rack () {
		(( quitting )) && return 1
		printf '\n--- Rack development launch %s ---\n' "$(date '+%Y-%m-%d %H:%M:%S %z')" >> "$dev_log" || return 1
		(
			export VCVMON_BRANCH="$(git -C "$VCVMON_REPO" symbolic-ref --short -q HEAD 2>/dev/null || git -C "$VCVMON_REPO" rev-parse --short HEAD 2>/dev/null || echo unknown)"
			export VCVMON_WORKTREE="$slot"
			print -r -- "vcvmon: launching $VCVMON_BRANCH from $VCVMON_REPO"
			export VCVMON_CONTROL="$VCVMON_PAUSE"
			_vcv_exec_dev "$tree_user" 2> >(tee -a -- "$dev_log" >&2)
		) &!
		runner_pid=$!
	}

	_vcvmon_stop_rack () {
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
		if [[ -n $main_link && ! "$main_link" -ef "$main_repo" ]] || ! _vcvmon_build_dev; then
			failed=1; dirty=0; _vcvmon_status failed
			_vcvmon_banner "1;97;41" "VCVMON BUILD FAILED - Rack left running   [r] retry"
			return 1
		fi
		# Dev rebuilds must also clean up a stuck owned Rack, just like Ctrl+C.
		_vcvmon_stop_rack 1 || { failed=1; dirty=0; _vcvmon_status failed; return 1; }
		_vcvmon_start_rack || { failed=1; dirty=0; _vcvmon_status failed; return 1; }
		print -r -- "$VCVMON_REPO" > "$VCVMON_PAUSE.active.tmp"
		mv -f "$VCVMON_PAUSE.active.tmp" "$VCVMON_PAUSE.active"
		stamp=$build_stamp
		dirty=0
		if [[ -f "$VCVMON_PAUSE" ]]; then _vcvmon_status paused; else _vcvmon_status watching; fi
	}

	_vcvmon_switch () {
		local target old_repo=$VCVMON_REPO old_user=$tree_user old_slot=$slot old_dirty=$dirty
		target=$(_vcv_tree "$main_repo" "$1") || { print -u2 "vcvmon: invalid worktree"; return 1; }
		[[ -n $main_link ]] || { print -u2 "vcvmon: missing primary plugin link"; return 1; }
		[[ $target != "$old_repo" ]] || return 0
		local next_slot=${target:t} next_user
		[[ $target == "$main_repo" ]] && next_slot=main
		next_user=$(_vcv_profile "$next_slot") || return 1
		slot=$next_slot
		tree_user=$next_user
		VCVMON_REPO=$target
		if ! _vcvmon_restart_rack "VCVMON switching to $target"; then
			print -u2 "vcvmon: switch failed. Still watching $old_repo"
			VCVMON_REPO=$old_repo
			slot=$old_slot
			tree_user=$old_user
			dirty=$old_dirty
			return 1
		fi
	}

	_vcvmon_banner "1;30;42" "VCVMON $VCVMON_VERSION dev RUNNING   [space] pause/resume   [r] rebuild   [q] quit"
	{
		stamp=$(_vcvmon_stamp)
		_vcvmon_restart_rack "VCVMON dev - building + launching Rack" || true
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

			if [[ -s "$VCVMON_PAUSE.use" ]]; then
				_vcvmon_switch "$(<"$VCVMON_PAUSE.use")" || true
				rm -f "$VCVMON_PAUSE.use"
			fi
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
		rm -f "$VCVMON_PAUSE" "$VCVMON_PAUSE.command" "$VCVMON_PAUSE.use" "$VCVMON_PAUSE.active"
		zsystem flock -u "$watcher_lock_fd"
		_vcvmon_status stopped
		_vcvmon_banner "1;97;41" "VCVMON STOPPED"
	}
}

# still usable from other terminals (or by an agent)
alias vcvpause='touch $VCVMON_PAUSE; echo "vcvmon paused"'
alias vcvresume='rm -f $VCVMON_PAUSE; echo "vcvmon resumed"'

# Existing .zshrc files source this file directly.
source "${${(%):-%x}:A:h}/vcv-worktrees.zsh"
source "${${(%):-%x}:A:h}/vcv-dist.zsh"
source "${${(%):-%x}:A:h}/vcv.zsh"
