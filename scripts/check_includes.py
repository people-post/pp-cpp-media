#!/usr/bin/env python3
"""What media's files may include.

Media builds on its own ground (AGENTS.md § What it builds on): its own headers ("media/..."), pp-cpp-common's
("common/..."), and of pp-cpp-mesh-types one header, the channel of a media frame. Nothing above it, and no other library of pp's.
SDL (<SDL3/...>) is for the device backend and the platform files alone (pp-specs cpp-source-layout CS022): the files in
SDL_FILES. The headers handed to a consumer never include it, one excepted that no consumer may include
(SdlAudioBootstrap.h, not in interface.txt).

Usage: scripts/check_includes.py [--self-test]
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (".h", ".hpp", ".cpp", ".cc", ".mm")
QUOTED = re.compile(r'^\s*#\s*(?:include|import)\s*"([^"]+)"', re.M)
ANGLED = re.compile(r"^\s*#\s*(?:include|import)\s*<([^>]+)>", re.M)
OWN = {"media", "common"}
ONE_HEADER = {"mesh/types/MediaChannel.h"}
# Folders of pp's other libraries: an include in angle brackets is held to the same rule.
PP_FOLDERS = OWN | {"mesh", "amp", "core", "crypto", "ui"}
SDL_FILES = re.compile(
    r"src/media/(Sdl\w+\.(h|cpp)|PlatformLog\.cpp|AndroidPlatform_Android\.cpp|AudioSession_Android\.cpp|"
    r"CameraCaptureOrientation_(Android\.cpp|Ios\.mm)|(Camera|Mic)Permission_Android\.cpp)$"
)


def wrong_in(rel: str, text: str) -> list[str]:
    out = []
    ours = QUOTED.findall(text) + [h for h in ANGLED.findall(text) if h.split("/", 1)[0] in PP_FOLDERS]
    for header in ours:
        if "/" not in header:
            continue  # beside the file
        if ".." in header.split("/"):
            out.append(f"{rel}: includes {header} (name a header by its path under src/, not by ..)")
        elif header.split("/", 1)[0] not in OWN and header not in ONE_HEADER:
            out.append(f"{rel}: includes {header} (media builds on pp-cpp-common and {', '.join(sorted(ONE_HEADER))})")
    for header in QUOTED.findall(text) + ANGLED.findall(text):
        if header.startswith("SDL") and not SDL_FILES.match(rel):
            out.append(f"{rel}: includes {header} (SDL is the device backend's and the platform files')")
    return out


def self_test() -> int:
    failed = 0
    for rel, text, want in (
        ("src/media/A.cpp", '#include "media/A.h"\n#include "common/Error.h"\n#include "mesh/types/MediaChannel.h"', 0),
        ("src/media/A.cpp", '#include "mesh/types/RelayNames.h"', 1),
        ("src/media/A.cpp", "#include <mesh/host/MeshHost.h>", 1),
        ("src/media/A.cpp", '  #  include "core/base/A.h" // why', 1),
        ("src/media/A.cpp", '#include "../other/A.h"', 1),
        ("src/media/A.cpp", '// #include "core/base/A.h"\n#include <vector>\n#include <opus.h>', 0),
        ("src/media/A.cpp", "#include <SDL3/SDL.h>", 1),
        ("src/media/tests/a_test.cpp", "#include <SDL3/SDL.h>", 1),
        ("src/media/SdlWavFile.cpp", "#include <SDL3/SDL.h>", 0),
        ("src/media/MicPermission_Android.cpp", "#include <SDL3/SDL_system.h>", 0),
    ):
        if (got := len(wrong_in(rel, text))) != want:
            print(f"FAIL: {rel} with {text!r}: {got} reported, not {want}")
            failed = 1
    if not failed:
        print("includes self-test: ok")
    return failed


def main() -> int:
    if sys.argv[1:] == ["--self-test"]:
        return self_test()
    files = subprocess.run(["git", "ls-files", "src"], cwd=ROOT, check=True, capture_output=True, text=True).stdout.split("\n")
    files = [f for f in files if f.endswith(SOURCE)]
    if not files:
        sys.exit("no source files under src/")
    wrong = [w for f in files for w in wrong_in(f, (ROOT / f).read_text(encoding="utf-8", errors="ignore"))]
    for line in wrong:
        print(f"FAIL: {line}")
    if wrong:
        return 1
    print(f"includes: ok ({len(files)} files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
