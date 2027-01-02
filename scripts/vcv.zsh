# Either entry point works with existing shell profiles.
if (( ! $+functions[_vcvmon_dev] )); then
	source "${${(%):-%x}:A:h}/vcvmon.zsh"
	return
fi
_vcv_plugins () {
	local arch
	arch=$(_vcv_arch) || return 1
	python3 "$VCVMON_REPO/scripts/vcv-plugins.py" "$VCVMON_RACK" "$VCVMON_USER_DIR/plugins-mac-$arch" "$@"
}

vcv () {
	emulate -L zsh
	local action=${1:-help}
	(( $# )) && shift
	case $action in
		build|check|docs|preview|dist)
			local VCVMON_REPO="$(_vcv_local_repo)"
			;;
	esac
	case $action in
		worktrees) _vcv_list_trees ;;
		data|patches) _vcv_open_folder "$action" "$@" ;;
		dev)
			if (( $# == 0 )); then
				_vcvmon_dev
			elif (( $# == 1 )) && [[ $1 == --once ]]; then
				_vcvmon_build_dev && _vcv_open_dev
			elif (( $# == 2 )) && [[ $1 == use ]]; then
				_vcv_request_tree "$2"
			else
				print -u2 "Usage: vcv dev [--once|use WORKTREE]"
				return 1
			fi
			;;
		open)
			(( $# == 0 )) || { print -u2 'Usage: vcv open'; return 1; }
			_vcv_open_dev
			;;
		mon) vcvmon "$@" ;;
		dist) _vcv_dist "$@" ;;
		plugins) _vcv_plugins "$@" ;;
		preset) _vcv_plugins preset "$@" ;;
		pause) touch "$VCVMON_PAUSE" ;;
		resume) rm -f "$VCVMON_PAUSE" ;;
		rebuild) print rebuild > "$VCVMON_PAUSE.command" ;;
		status)
			local state=stopped last=0
			if [[ -r "$VCVMON_PAUSE.status" ]]; then
				read -r state last < "$VCVMON_PAUSE.status"
				if [[ $state != building ]] && (( $(date +%s) - last > 5 )); then state=offline; fi
			fi
			print -r -- "vcv dev: $state"
			local active=$VCVMON_REPO
			[[ -s "$VCVMON_PAUSE.active" ]] && active=$(<"$VCVMON_PAUSE.active")
			print -r -- "Repo: $active"
			[[ -s "$VCVMON_PAUSE.use" ]] && print -r -- "Requested: $(<"$VCVMON_PAUSE.use")"
			[[ -s "$VCVMON_PAUSE.next" ]] && print -r -- "Next launch: $(<"$VCVMON_PAUSE.next")"
			print -r -- "Rack: $VCVMON_RACK"
			;;
		logs) tail -n 60 -F "${VCVMON_DEV_LOG:-$VCVMON_RACK/vcvmon.log}" ;;
		build|check) (cd "$VCVMON_REPO" && scripts/dev.sh "$action") ;;
		docs) node "$VCVMON_REPO/scripts/docs/preview.mjs" "$@" ;;
		preview) (cd "$VCVMON_REPO" && scripts/preview-module.sh "$@") ;;
		help|-h|--help)
			print -r -- 'vcv dev                       Build, launch and watch dev Rack
vcv dev --once                Build and open dev Rack without watching
vcv open                      Open existing dev Rack without building or watching
vcv worktrees                 List local worktrees and branches
vcv data [WORKTREE]           Open the Rack data folder in Finder
vcv patches [WORKTREE]        Open the patches folder in Finder
vcv dev use WORKTREE          Select main, alpha, bravo, charlie or delta
vcv dist [latest|library|VERSION]  Build locally or install a release and open Rack
  latest uses GitHub, library matches the VCV Library version
vcv plugins [list|reset]      List plugins or disable CLI-managed links
vcv plugins on|off NAME...    Enable or disable dev plugins
vcv plugins build NAME        Clone if configured and build a source plugin
vcv preset [NAME]             List or apply dev plugin presets
vcv pause|resume|rebuild      Control the dev watcher
vcv status|logs               Inspect the dev watcher
vcv docs [module]             Preview manuals with live reload
vcv build|check|preview       Run project tools'
			;;
		*) print -u2 "Unknown command: $action. Try vcv help"; return 1 ;;
	esac
}

vcvmon () {
	if [[ ${1:-dev} == dist ]]; then
		vcv "$@"
	elif [[ ${1:-dev} == dev && $# -le 1 ]]; then
		_vcvmon_dev
	else
		print -u2 'Usage: vcvmon [dev|dist [latest|library|VERSION]]'
		return 1
	fi
}

_vcv_complete () {
	if (( CURRENT == 2 )); then
		compadd dev open worktrees data patches dist plugins preset pause resume rebuild status logs build check preview docs help
	elif [[ $words[2] == (data|patches) && CURRENT -eq 3 ]]; then
		compadd -a VCV_WORKTREE_SLOTS
	elif [[ $words[2] == dev && CURRENT -eq 3 ]]; then
		compadd -- use --once
	elif [[ $words[2] == dev && $words[3] == use && CURRENT -eq 4 ]]; then
		compadd -a VCV_WORKTREE_SLOTS
	elif [[ $words[2] == plugins && CURRENT -eq 3 ]]; then
		compadd list on off reset build
	elif [[ $words[2] == plugins || $words[2] == preset ]]; then
		local action=$words[3]
		[[ $words[2] == preset ]] && action=preset
		local -a candidates
		candidates=(${(f)"$(_vcv_plugins complete "$action")"})
		compadd -a candidates
	elif [[ $words[2] == dist ]]; then
		compadd latest library ${(f)"$(git -C "$VCVMON_REPO" tag --list 'v2.*' | sed 's/^v//')"}
	fi
}
if (( $+functions[compdef] )); then compdef _vcv_complete vcv; fi
