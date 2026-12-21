"""Manage optional links in a source Rack checkout. Python 3.11+, no packages."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tomllib


def read_config(file, section):
    if not file.exists():
        return {}
    with file.open("rb") as stream:
        return tomllib.load(stream).get(section, {})


def slug(folder):
    try:
        value = json.loads((folder / "plugin.json").read_text())["slug"]
        if isinstance(value, str) and re.fullmatch(r"[A-Za-z0-9_-]+", value):
            return value
    except (OSError, ValueError, KeyError, TypeError):
        pass
    return None


def children(folder):
    return sorted(folder.iterdir()) if folder.is_dir() else []


def main(rack, library, *args):
    rack, library = Path(rack).absolute(), Path(library)
    active = rack / "plugins"
    if not active.is_dir() or active.resolve() == library.resolve():
        raise ValueError("expected a separate development Rack/plugins directory")
    config = Path(os.environ.get("VCV_CONFIG_DIR", "~/.config/vcv")).expanduser()
    repos = read_config(config / "plugins.toml", "plugins")
    presets = {"minimal": [], **read_config(config / "presets.toml", "presets")}
    # A second symlink marks ownership without a database. Existing direct
    # links, real directories and the installed library are never removed.
    links = rack / ".vcv-links"
    if links.is_symlink():
        raise ValueError(f"unexpected symlink at {links}")
    fixed, managed, sources, binaries = {}, {}, {}, {}
    for entry in children(active):
        if entry.is_symlink() and entry.readlink() == links / entry.name:
            managed[entry.name] = entry
        elif entry.is_dir():
            fixed[slug(entry) or entry.name] = entry
    for entry in children(library):
        name = slug(entry)
        if name and (entry / "plugin.dylib").is_file():
            binaries[name] = entry
    source_root = rack.parent / "plugins"
    for entry in children(source_root):
        name = slug(entry)
        if name:
            sources[name] = entry
    checkouts = {}
    for name, spec in repos.items():
        if not re.fullmatch(r"[A-Za-z0-9_-]+", name):
            raise ValueError(f"invalid plugin slug: {name}")
        if isinstance(spec, str):
            spec = {"git": spec}
            repos[name] = spec
        checkouts[name] = Path(spec.get("path", source_root / name)).expanduser().absolute()
        sources[name] = checkouts[name] / spec.get("subdir", "")
    available = sorted(set(sources) | set(binaries) | set(fixed) | set(managed), key=str.lower)

    def target(name):
        src = sources.get(name)
        if src and slug(src) == name and (src / "plugin.dylib").is_file():
            return src
        return binaries.get(name)

    def build(name):
        if name not in sources:
            raise ValueError(f"no source configured for {name}")
        src = sources[name]
        url = repos.get(name, {}).get("git")
        checkout = checkouts.get(name, src)
        if not checkout.exists() and url:
            checkout.parent.mkdir(parents=True, exist_ok=True)
            subprocess.run(["git", "clone", "--recursive", "--", url, checkout], check=True)
        if slug(src) != name:
            raise ValueError(f"expected {name} plugin.json in {src}")
        subprocess.run(["make", "-C", src, f"RACK_DIR={rack}"], check=True)
        if not (src / "plugin.dylib").is_file():
            raise ValueError(f"build produced no plugin.dylib in {src}")

    def apply(enable, disable):
        # Resolve the whole request before replacing a working preset.
        for name in enable | disable:
            if name not in available or name in fixed:
                raise ValueError(f"{name} is unknown or manually managed")
        for name in enable:
            if not target(name):
                raise ValueError(f"{name} needs a build: vcv plugins build {name}")
            if name not in managed and os.path.lexists(active / name):
                raise ValueError(f"already exists: {active / name}")
            if os.path.lexists(links / name) and not (links / name).is_symlink():
                raise ValueError(f"not a link: {links / name}")
        for name in sorted(enable):
            links.mkdir(exist_ok=True)
            marker = links / name
            if marker.is_symlink():
                marker.unlink()
            marker.symlink_to(target(name))
            if name not in managed:
                (active / name).symlink_to(marker)
            print(f"on  {name} -> {target(name)}")
        for name in sorted(disable & managed.keys()):
            managed[name].unlink()
            marker = links / name
            if marker.is_symlink():
                marker.unlink()
            print(f"off {name}")
        print("Changes take effect on the next dev Rack launch.")

    match list(args):
        case [] | ["list"]:
            for name in available:
                state = "fixed" if name in fixed else "on" if name in managed else "off"
                path = fixed.get(name) or managed.get(name) or target(name)
                print(f"{state:5} {name:32} {path.resolve() if path else 'needs build'}")
        case ["on", name, *rest]:
            apply({name, *rest}, set())
        case ["off", name, *rest]:
            apply(set(), {name, *rest})
        case ["reset"]:
            apply(set(), set(managed))
        case ["build", name]:
            build(name)
        case ["preset"]:
            for name in sorted(presets):
                print(name)
        case ["preset", name] if name in presets:
            wanted = set(presets[name]) - fixed.keys()
            apply(wanted, managed.keys() - wanted)
        case ["complete", action]:
            choices = {"on": set(available) - fixed.keys() - managed.keys(),
                       "off": managed, "build": sources, "preset": presets}
            for name in sorted(choices.get(action, [])):
                print(name)
        case _:
            raise ValueError("usage: vcv plugins [list|on NAME...|off NAME...|build NAME|reset] or vcv preset [NAME]")


if __name__ == "__main__":
    try:
        main(*sys.argv[1:])
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f"vcv: {error}")
