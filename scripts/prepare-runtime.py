#!/usr/bin/env python3
"""Reuse verified official runtime artifacts, rebuilding only on cache misses."""

import argparse
import hashlib
import json
import os
import sys
sys.dont_write_bytecode = True
from pathlib import Path
import platform
import shlex
import subprocess
import time
from lib.runtime_layout import codec_runtime, runtime_root, sanitizer_startup

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from lib.source_archives import SourceArchives
BUILDERS = ("build-codec-runtime.sh", "build-codec-runtime.ps1", "upstream_baseline.py", "build-native-dependencies.py")
MODULE_BUILD_INPUTS = ("cmake/native-dependencies/CMakeLists.txt", "cmake/CxxStandard.cmake",
                       "cmake/ModuleToolchain.cmake",
                       "cmake/StaticAnalysis.cmake", ".clang-tidy",
                       "scripts/lib/msvc-toolchain.ps1",
                       "scripts/lib/module_cache_launcher.py", "scripts/lib/clang_tidy_launcher.py")


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fingerprint(root, sanitizer_runtime=True):
    windows = platform.system() == "Windows"
    compiler = shlex.split(os.environ.get("CXX", "cl" if windows else "c++"))
    version = subprocess.run([*compiler, "/Bv" if windows else "--version"],
                             capture_output=True).stdout
    # MSVC emits some version details on stderr and exits nonzero without input.
    if windows:
        probe = subprocess.run([*compiler], capture_output=True)
        version += probe.stdout + probe.stderr
    baseline = json.loads((root / "docs/upstream-baseline.json").read_text())
    sources = SourceArchives(root, baseline)
    exact_overrides = (sorted(set(baseline.get("overrides", {})) & set(baseline.get("exact", [])))
                       if not baseline.get("original_archive") else [])
    return {"baseline": {key: baseline.get(key) for key in
                         ("repository", "revision", "overrides", "runtime_format_sources",
                          "runtime_original_edits", "runtime_include_only")},
            "runtime_sources": {path: hashlib.sha256(sources.read_bytes(path)).hexdigest() for path in
                                baseline.get("runtime_adapted", []) + exact_overrides +
                                baseline.get("runtime_dependencies", [])},
            "original_sources": {item["local"]: sha(root / item["local"])
                                 for item in baseline.get("originals", {}).values() if "local" in item},
            "original_archive": ({baseline["original_archive"]["local"]:
                                  sha(root / baseline["original_archive"]["local"])}
                                 if baseline.get("original_archive") else {}),
            "builders": {name: sha(root / "scripts" / name) for name in BUILDERS},
            "source_archive_tool": sha(ROOT / "scripts/lib/source_archives.py"),
            "module_build": {name: sha(root / name) for name in MODULE_BUILD_INPUTS},
            "cache_version": sha(Path(__file__)),
            "system": platform.system(), "architecture": platform.machine(),
            "sanitizer_runtime": bool(sanitizer_runtime),
            "compiler": compiler, "compiler_version": hashlib.sha256(version).hexdigest(),
            "environment": {key: os.environ.get(key, "") for key in
                            ("CC", "CXX", "CFLAGS", "CXXFLAGS", "LDFLAGS", "SDKROOT",
                             "CPLUS_INCLUDE_PATH", "VCToolsVersion", "WindowsSDKVersion",
                             "VSCMD_ARG_TGT_ARCH", "POCKETZIP_ENABLE_CLANG_TIDY",
                             "POCKETZIP_ZSTD_ASM")}}


def artifact_paths(windows, runtime_prefix="codec-runtime", packed=False):
    runtime = ["pocketzip-cli.exe", "pocketzip-codecs.dll"] if windows else [
        "pocketzip-cli", "pocketzip-codecs.so"]
    if packed:
        suffix = ".dll" if windows else ".so"
        runtime += [f"Formats/pocketzip-format-{name}{suffix}" for name in ("extra", "rar")]
    return [runtime_prefix + "/" + name for name in runtime + ["runtime.json", "LICENSE.txt"]]


def cache_valid(build, record, key, paths):
    if record.get("fingerprint") != key or set(record.get("artifacts", {})) != set(paths):
        return False
    return all(not (build / name).is_symlink() and (build / name).is_file()
               and sha(build / name) == record["artifacts"][name] for name in paths)


def prepare(root, sanitizer_runtime=True, preset="dev"):
    root = root.resolve()
    started = time.monotonic()
    build = runtime_root(root, preset)
    directory = codec_runtime(root, preset)
    directory.parent.mkdir(parents=True, exist_ok=True)
    stamp = directory.parent / "runtime-cache.json"
    key = fingerprint(root, sanitizer_runtime)
    runtime_prefix = directory.relative_to(build).as_posix()
    windows = platform.system() == "Windows"
    packed = preset.endswith("release")
    paths = artifact_paths(windows, runtime_prefix, packed)
    try:
        record = json.loads(stamp.read_text())
    except (OSError, ValueError):
        record = {}
    if cache_valid(build, record, key, paths):
        print(f"Runtime cache: hit ({time.monotonic() - started:.2f}s)", flush=True)
        return
    print("Runtime cache: miss; building pinned engine", flush=True)
    if stamp.is_symlink():
        raise ValueError("Refusing symlink runtime cache record")
    stamp.unlink(missing_ok=True)
    environment = dict(os.environ, POCKETZIP_RUNTIME_SANITIZERS=str(int(sanitizer_runtime)))
    environment["POCKETZIP_PACKED_CODEC_RUNTIME"] = str(int(packed))
    if windows:
        command = ["powershell.exe", "-NoProfile", "-ExecutionPolicy", "RemoteSigned",
                   "-File", str(root / "scripts/build-codec-runtime.ps1"),
                   "-Architecture", os.environ.get("VSCMD_ARG_TGT_ARCH", "x64"),
                   "-OutputDirectory", str(directory)]
    else:
        toolchain = {field: key.get(field) for field in ("compiler", "compiler_version", "environment")}
        environment["POCKETZIP_RUNTIME_TOOLCHAIN"] = hashlib.sha256(
            json.dumps(toolchain, sort_keys=True).encode()).hexdigest()
        command = ["bash", str(root / "scripts/build-codec-runtime.sh"), str(directory)]
    subprocess.run(command, cwd=root, env=environment, check=True)
    record = {"fingerprint": key, "artifacts": {name: sha(build / name) for name in paths}}
    temporary = stamp.with_suffix(".tmp")
    temporary.write_text(json.dumps(record, indent=2) + "\n")
    temporary.replace(stamp)
    print(f"Runtime prepared ({time.monotonic() - started:.2f}s)", flush=True)


def main():
    from lib.toolchain import apply_environment
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--preset", default="dev", help="Use the build preset's shared toolchain")
    parser.add_argument("--sanitizer-runtime", choices=["auto", "on", "off"], default="auto",
                        help="Link the Unix console host with sanitizer runtimes for instrumented plugins")
    args = parser.parse_args()
    apply_environment(ROOT, args.preset, require_qt=False)
    startup = (sanitizer_startup(ROOT, args.preset) if args.sanitizer_runtime == "auto"
               else args.sanitizer_runtime == "on")
    prepare(ROOT, startup, args.preset)


if __name__ == "__main__":
    main()
