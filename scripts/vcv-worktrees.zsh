# Slot names belong to checkouts. A branch can move without moving its color.
typeset -ga VCV_WORKTREE_SLOTS=(main alpha bravo charlie delta)

_vcv_tree () {
	local anchor=$1 selector=$2 entry tree found slot=main records
	records=$(git -C "$anchor" worktree list --porcelain -z 2>/dev/null) || return 1
	for entry in "${(@0)records}"; do
		[[ $entry == "worktree "* ]] || continue
		tree=${entry#worktree }
		# Internally we also validate absolute paths for local builds and
		# requests already resolved by the CLI.
		if [[ "$selector" == "$tree" || "$selector" == "${slot:-${tree:t}}" ]]; then
			if [[ -n $found && "$found" != "$tree" ]]; then
				print -u2 "vcv: multiple checkouts for $selector"
				return 1
			fi
			found=$tree
			[[ $selector == main ]] && break
		fi
		slot=""
	done
	[[ -n $found && -f "$found/plugin.json" && -e "$found/.git" ]] || return 1
	# A prunable worktree path could have been replaced by a different repo.
	local common=$(git -C "$anchor" rev-parse --path-format=absolute --git-common-dir)
	local selected=$(git -C "$found" rev-parse --path-format=absolute --git-common-dir)
	[[ -n $common && "$selected" -ef "$common" ]] || return 1
	print -r -- "$found"
}

_vcv_list_trees () {
	local slot tree branch marker active=""
	[[ -s "$VCVMON_PAUSE.active" ]] && active=$(<"$VCVMON_PAUSE.active")
	for slot in $VCV_WORKTREE_SLOTS; do
		if ! tree=$(_vcv_tree "$VCVMON_REPO" "$slot"); then
			printf '  %-8s %s\n' "$slot" "not set up"
			continue
		fi
		branch=$(git -C "$tree" symbolic-ref --short -q HEAD || git -C "$tree" rev-parse --short HEAD)
		marker=" "
		[[ $tree == "$active" ]] && marker="*"
		printf '%s %-8s %-20s %s\n' "$marker" "$slot" "$branch" "$tree"
	done
}

_vcv_local_repo () {
	local root=$(git rev-parse --show-toplevel 2>/dev/null)
	if [[ -n $root ]] && _vcv_tree "$VCVMON_REPO" "$root"; then return 0; fi
	print -r -- "$VCVMON_REPO"
}

_vcv_request_tree () {
	local target
	(( ${VCV_WORKTREE_SLOTS[(Ie)$1]} )) || {
		print -u2 "vcv: choose a worktree: $VCV_WORKTREE_SLOTS"
		return 1
	}
	target=$(_vcv_tree "$VCVMON_REPO" "$1") || {
		print -u2 "vcv: unknown worktree '$1'. See vcv worktrees."
		return 1
	}
	# Publish the whole request at once, separately from toolbar commands.
	local probe
	zmodload zsh/system || return 1
	touch "$VCVMON_PAUSE.lock" || return 1
	if zsystem flock -t 0 -f probe "$VCVMON_PAUSE.lock" 2>/dev/null; then
		# Serialize the next launch selection with watcher startup.
		{
			print -r -- "$target" > "$VCVMON_PAUSE.next" || return 1
			print -r -- "Next vcv dev: $target"
		} always {
			zsystem flock -u "$probe"
		}
		return 0
	fi
	[[ -s "$VCVMON_PAUSE.active" ]] || {
		print -u2 "vcv: watcher starting or outdated. Check vcv status."
		return 1
	}
	local request
	request=$(mktemp "$VCVMON_PAUSE.use.XXXXXX") || return 1
	if ! print -r -- "$target" > "$request" || ! ln "$request" "$VCVMON_PAUSE.use" 2>/dev/null; then
		rm -f "$request"
		print -u2 "vcv: cannot queue switch, check vcv status"
		return 1
	fi
	rm -f "$request"
	print -r -- "Switch queued: $target"
}

_vcv_profile () {
	(( ${VCV_WORKTREE_SLOTS[(Ie)$1]} )) || {
		print -u2 "vcv: choose a worktree: $VCV_WORKTREE_SLOTS"
		return 1
	}
	print -r -- "${VCVMON_DATA_DIR:-${VCVMON_RACK:h}/vcv-rack-data}/$1"
}

_vcv_open_folder () {
	(( $# <= 2 )) || { print -u2 "Usage: vcv $1 [WORKTREE]"; return 1; }
	local slot=${2:-main} selected folder
	if (( $# == 1 )); then
		if [[ -s "$VCVMON_PAUSE.active" ]]; then
			selected=$(<"$VCVMON_PAUSE.active")
		elif [[ -s "$VCVMON_PAUSE.next" ]]; then
			selected=$(<"$VCVMON_PAUSE.next")
		fi
		if [[ -n $selected && "$selected" != "$(_vcv_tree "$VCVMON_REPO" main)" ]]; then
			slot=${selected:t}
		fi
	fi
	folder=$(_vcv_profile "$slot") || return 1
	[[ $1 == patches ]] && folder+=/patches
	mkdir -p "$folder" && open "$folder"
}

# Each dev profile mirrors enabled plugin links from the Rack checkout.
_vcv_tree_plugins () {
	local user_dir=$1 repo=$2 main_link=$3 plugin link
	local plugins="$user_dir/plugins"
	[[ ! -L "$user_dir" && ! -L "$plugins" ]] || return 1
	mkdir -p "$plugins" || return 1
	for link in "$plugins"/*(N); do
		[[ -L "$link" ]] || { print -u2 "vcv: unexpected file $link"; return 1; }
		if [[ ! -d "$VCVMON_RACK/plugins/${link:t}" ]]; then
			rm "$link" || return 1
		fi
	done
	for plugin in "$VCVMON_RACK"/plugins/*(N-/); do
		link="$plugins/${plugin:t}"
		[[ "$plugin" == "$main_link" ]] && plugin=$repo
		[[ "$link" -ef "$plugin" ]] || ln -sfn "$plugin" "$link" || return 1
	done
}
