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
	print -u2 "vcvmon: Rack has not quit; close its dialog and retry"
	return 1
}

# GitHub release tags and filenames are resolved before touching installed Rack.
_vcv_release () {
	local repo=freddyz/computerscare-vcv-modules
	local requested=$1 arch=$2 dir=$3 endpoint=latest metadata tag asset digest actual
	if [[ $requested != latest ]]; then
		[[ $requested =~ '^v?[0-9]+\.[0-9]+\.[0-9]+[a-zA-Z0-9.-]*$' ]] || {
			print -u2 'Usage: vcv dist [latest|2.4.3]'
			return 1
		}
		endpoint=tags/v${requested#v}
	fi
	metadata=$(gh api "repos/$repo/releases/$endpoint") || return 1
	tag=$(jq -er '.tag_name' <<< "$metadata") || return 1
	[[ $tag =~ '^v?[0-9]+\.[0-9]+\.[0-9]+[a-zA-Z0-9.-]*$' ]] || return 1
	local base="computerscare-${tag#v}-mac"
	asset=$(jq -er --arg base "$base" --arg arch "$arch" '
		[.assets[].name] as $names |
		[$base+"-"+$arch+".vcvplugin", $base+"-universal.vcvplugin", $base+".vcvplugin"] |
		map(select(. as $name | $names | index($name))) | first' <<< "$metadata") || {
		print -u2 "vcv: no compatible mac-$arch package for $tag"
		return 1
	}
	print -u2 "vcv: GitHub release $tag ($asset)"
	gh release download "$tag" --repo "$repo" --pattern "$asset" --dir "$dir" || return 1
	digest=$(jq -r --arg name "$asset" '.assets[] | select(.name==$name) | .digest // empty' <<< "$metadata") || return 1
	if [[ -n "$digest" ]]; then
		actual=$(shasum -a 256 "$dir/$asset") || return 1
		[[ $digest == "sha256:${actual%% *}" ]] || { print -u2 "vcv: checksum mismatch for $asset"; return 1; }
	fi
	# Older releases have no published digest. Check the actual Rack archive too.
	tar -xOf "$dir/$asset" computerscare/plugin.json | jq -e --arg v "${tag#v}" '.slug=="computerscare" and .version==$v' >/dev/null &&
		tar -tf "$dir/$asset" | grep -Ex '(\./)?computerscare/plugin\.dylib' >/dev/null || {
		print -u2 "vcv: invalid release archive for $tag"
		return 1
	}
	# Legacy Rack 2 releases used a single "-mac" asset without a CPU suffix.
	if [[ $asset == "$base.vcvplugin" ]]; then
		local cpu=$arch
		[[ $cpu == x64 ]] && cpu=x86_64
		tar -xOf "$dir/$asset" computerscare/plugin.dylib > "$dir/plugin.dylib" &&
			lipo "$dir/plugin.dylib" -verify_arch "$cpu" || {
			print -u2 "vcv: $tag does not support $cpu"
			return 1
		}
	fi
	print -r -- "$dir/$asset"
}

_vcv_arch () {
	case $(uname -m) in
		arm64) print arm64 ;;
		x86_64) print x64 ;;
		*) print -u2 'vcv: unsupported Mac architecture'; return 1 ;;
	esac
}

_vcv_dist () {
	emulate -L zsh
	unsetopt BG_NICE
	setopt pipefail
	(( $# <= 1 )) || { print -u2 'Usage: vcv dist [latest|VERSION]'; return 1; }
	local app="$VCVMON_APP/Contents/MacOS/Rack" arch package plugins_dir tmp staged
	[[ -x $app ]] || { print -u2 "vcv: Rack executable missing at $app"; return 1; }
	arch=$(_vcv_arch) || return 1
	plugins_dir="$VCVMON_USER_DIR/plugins-mac-$arch"
	[[ ! -L "$plugins_dir/computerscare" ]] || { print -u2 "vcv: refusing to replace a linked computerscare installation"; return 1; }
	tmp=$(mktemp -d "${TMPDIR:-/tmp}/vcv-dist.XXXXXXXX") || return 1
	{
		if (( $# )); then
			package=$(_vcv_release "$1" "$arch" "$tmp") || return 1
		else
			[[ -f "$VCVMON_SDK/plugin.mk" ]] || { print -u2 'vcv: set VCVMON_SDK to your Rack SDK'; return 1; }
			(cd "$VCVMON_REPO" && make RACK_DIR="$VCVMON_SDK" dist) || {
				print -u2 'vcv: BUILD FAILED - Rack left running'
				return 1
			}
			local packages=("$VCVMON_REPO"/dist/computerscare-*-mac-$arch.vcvplugin(N.))
			(( ${#packages} == 1 )) || { print -u2 "vcv: expected one mac-$arch build"; return 1; }
			package=$packages[1]
		fi
		local pending
		for pending in "$plugins_dir"/computerscare-[0-9]*.vcvplugin(N); do
			[[ $pending == "$plugins_dir/${package:t}" ]] || {
				print -u2 "vcv: another computerscare package is pending: $pending"
				return 1
			}
		done
		mkdir -p "$plugins_dir" || return 1
		staged=$(mktemp "$plugins_dir/.vcv-dist.XXXXXXXX") || return 1
		cp "$package" "$staged" || return 1
		_vcvmon_close_dist || return 1
		mv -f "$staged" "$plugins_dir/${package:t}" || return 1
		print -r -- "vcv: staged ${package:t} for Rack startup"
		(unset VCVMON_CONTROL; cd "${app:h}" && RACK_USER_DIR="$VCVMON_USER_DIR" exec ./Rack </dev/null >/dev/null 2>&1) &!
	} always {
		[[ -z "$staged" ]] || rm -f "$staged"
		rm -rf "$tmp"
	}
}
