#!/usr/bin/env python3
"""Run Beek's current C++ name generator without launching or linking Rack."""
import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent.parent


def jansson_flags():
    if shutil.which("pkg-config"):
        result = subprocess.run(["pkg-config", "--cflags", "--libs", "jansson"],
                                capture_output=True, text=True)
        if result.returncode == 0:
            return shlex.split(result.stdout)
    prefixes = []
    if os.environ.get("JANSSON_PREFIX"):
        prefixes.append(Path(os.environ["JANSSON_PREFIX"]))
    for key in ("RACK_DIR", "RACK_SDK"):
        if os.environ.get(key):
            prefixes.append(Path(os.environ[key]) / "dep")
    prefixes += [Path.home() / "dev/VCV-Rack" / rack / "dep"
                 for rack in ("Rack", "Rack-SDK")]
    for prefix in prefixes:
        library = prefix / "lib/libjansson.a"
        if library.exists() and (prefix / "include/jansson.h").exists():
            return ["-I" + str(prefix / "include"), str(library)]
    raise SystemExit("Jansson not found. Install its development package or set JANSSON_PREFIX.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--count", type=int, default=40)
    parser.add_argument("--seed", type=lambda s: int(s, 0), default=0)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--baseline", action="store_true", help="Use the original untiered generator")
    modes.add_argument("--examples", action="store_true", help="Forty topology fixtures in five related module groups")
    modes.add_argument("--spectrum", action="store_true", help="Spread examples across indexed formats, including rare ones")
    parser.add_argument("--vocabulary", type=Path,
                        default=ROOT / "res/programs/beekapoo-names.json")
    args = parser.parse_args()
    if args.count < 0 or args.seed < 0 or args.seed + args.count > 2**32:
        parser.error("count and seed must describe a range of unsigned 32-bit seeds")
    sources = [ROOT / "scripts/beekapoo-names.cpp",
               ROOT / "src/Blunch/BlunchRandomProgram.cpp"]
    dependencies = sources + [ROOT / "src" / path for path in (
        "Blunch/BlunchRandomProgram.hpp",
        "Beekapoo/generation/BeekapooNameGenerator.hpp",
        "Beekapoo/panel/BeekapooIdentity.hpp",
        "Beekapoo/generation/BeekapooNameJson.hpp",
        "Beekapoo/generation/BeekapooIndexedNames.hpp")]
    binary = ROOT / "build/tools/beekapoo-names"
    if not binary.exists() or any(p.stat().st_mtime > binary.stat().st_mtime
                                  for p in dependencies):
        binary.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(shlex.split(os.environ.get("CXX", "c++")) +
                       ["-std=c++11", "-O2", "-I" + str(ROOT / "src")] +
                       [str(p) for p in sources] + jansson_flags() +
                       ["-o", str(binary)], check=True)
    mode = (str(ROOT / "tests/fixtures/beekapoo-name-groups.json") if args.examples
            else "baseline" if args.baseline else "spectrum" if args.spectrum else "tiered")
    subprocess.run([str(binary), str(args.vocabulary), str(args.count),
                    str(args.seed), mode], check=True)


if __name__ == "__main__":
    main()
