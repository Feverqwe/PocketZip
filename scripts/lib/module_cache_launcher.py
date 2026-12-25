#!/usr/bin/env python3
"""Cache MSVC importers safely and keep interface/object outputs paired."""

import os
from pathlib import Path
import subprocess
import sys


def module_cache_inputs(arguments):
    producers = {"interface", "ifcoutput", "exportheader"}
    imports = []
    for argument in arguments:
        if argument.startswith(("-", "/")) and argument.lstrip("-/").lower() in producers:
            return None
        if not argument.startswith("@"):
            continue
        response = Path(argument[1:].strip('"'))
        if response.suffix != ".modmap":
            continue
        # CMake writes one -reference "module=path" entry per line. Preserve
        # backslashes and spaces rather than applying POSIX shell unescaping.
        for line in response.read_text(encoding="utf-8-sig").splitlines():
            parts = line.strip().split(maxsplit=1)
            if parts and parts[0].lstrip("-/").lower() in producers:
                return None
            if len(parts) == 2 and parts[0] in ("-reference", "/reference"):
                _, separator, name = parts[1].strip('"').partition("=")
                if separator:
                    imports.append(Path(name.strip('"')))
    return imports


def main():
    arguments = sys.argv[1:]
    # ccache restores the object alone, not MSVC's additional IFC output.
    # Ninja still reuses completed interface builds; only a dirty producer
    # needs the compiler. Keep ordinary sources and importers in ccache.
    imports = module_cache_inputs(arguments)
    if imports is None:
        return subprocess.call(arguments[1:])
    modules = {}
    for module in imports:
        if not module.is_file():
            raise FileNotFoundError(f"Imported module is missing: {module}")
        modules[str(module.resolve())] = None
    environment = os.environ.copy()
    if modules:
        existing = environment.get("CCACHE_EXTRAFILES")
        environment["CCACHE_EXTRAFILES"] = os.pathsep.join(
            ([existing] if existing else []) + list(modules))
    return subprocess.call(arguments, env=environment)


if __name__ == "__main__":
    sys.exit(main())
