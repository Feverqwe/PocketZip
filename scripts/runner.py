#!/usr/bin/env python3
"""Run the shared runner CLI from this checkout."""
import os
from pathlib import Path
import shutil
import sys

entry = shutil.which("runner")
if entry is None:
    raise SystemExit("The shared runner CLI (runner) must be available on PATH.")
os.chdir(Path(__file__).resolve().parents[1])
os.execv(entry, [entry, *sys.argv[1:]])
