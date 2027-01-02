# Resolve only registered checkouts of the configured computerscare repository.
# "main" always means the primary checkout, regardless of its branch.
_vcv_tree () {
	local anchor=$1 selector=$2 entry tree candidate found
	local records
	records=$(git -C "$anchor" worktree list --porcelain -z 2>/dev/null) || return 1
	local primary=1
	for entry in "${(@0)records}"; do
		case $entry in
			"worktree "*)
				tree=${entry#worktree }
				if [[ $selector == main && $primary == 1 ]]; then
					found=$tree
					break
				fi
				primary=0
				candidate=${tree:t}
				;;
			"branch refs/heads/"*) candidate=${entry#branch refs/heads/} ;;
			*) continue ;;
		esac
		if [[ "$selector" == "$candidate" || "$selector" == "$tree" ]]; then
			if [[ -n $found && "$found" != "$tree" ]]; then
				print -u2 "vcv: ambiguous worktree, use its absolute path"
				return 1
			fi
			found=$tree
		fi
	done
	[[ -n $found && -f "$found/plugin.json" && -e "$found/.git" ]] || return 1
	# A prunable worktree path could have been replaced by a different repo.
	local common=$(git -C "$anchor" rev-parse --path-format=absolute --git-common-dir)
	local selected=$(git -C "$found" rev-parse --path-format=absolute --git-common-dir)
	[[ -n $common && "$selected" -ef "$common" ]] || return 1
	print -r -- "$found"
}

_vcv_local_repo () {
	local root=$(git rev-parse --show-toplevel 2>/dev/null)
	if [[ -n $root ]] && _vcv_tree "$VCVMON_REPO" "$root"; then return 0; fi
	print -r -- "$VCVMON_REPO"
}

_vcv_request_tree () {
	local target
	target=$(_vcv_tree "$VCVMON_REPO" "$1") || {
		print -u2 "vcv: unknown worktree '$1'. See vcv worktrees."
		return 1
	}
	# Publish the whole request at once, separately from toolbar commands.
	[[ -s "$VCVMON_PAUSE.active" ]] || {
		print -u2 "vcv: start or restart the worktree-aware watcher with vcv dev"
		return 1
	}
	local probe
	zmodload zsh/system || return 1
	if zsystem flock -t 0 -f probe "$VCVMON_PAUSE.lock" 2>/dev/null; then
		zsystem flock -u "$probe"
		print -u2 "vcv: watcher is offline"
		return 1
	fi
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

# Secondary sessions share the enabled plugins, but never the main Rack
# autosave, settings, or computerscare symlink. Only manage our own links.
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
