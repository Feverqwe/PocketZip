#!/usr/bin/env python3
"""Verify that bundled Qt catalogs cover the same application messages."""

import sys
import xml.etree.ElementTree as ET
from pathlib import Path


def read_catalog(path):
    messages = {}
    for context in ET.parse(path).findall("context"):
        for message in context.findall("message"):
            translation = message.find("translation")
            status = translation.get("type") if translation is not None else None
            if status in {"vanished", "obsolete"}:
                continue
            key = (
                context.findtext("name", ""),
                message.findtext("source", ""),
                message.findtext("comment", ""),
                message.get("numerus") == "yes",
            )
            finished = translation is not None and status != "unfinished"
            if finished:
                forms = translation.findall("numerusform") if key[3] else [translation]
                finished = bool(forms) and all("".join(form.itertext()).strip() for form in forms)
            messages[key] = finished
    return messages


def main():
    directory = Path(__file__).resolve().parents[1] / "translations"
    english = directory / "pocketzip_en.ts"
    paths = sorted(directory.glob("pocketzip_*.ts"))
    if english not in paths or len(paths) < 2:
        print("Expected an English plural catalog and translated Qt catalogs.", file=sys.stderr)
        return 1

    catalogs = {}
    for path in paths:
        try:
            catalogs[path] = read_catalog(path)
        except (ET.ParseError, OSError) as error:
            print(f"{path.name}: {error}", file=sys.stderr)
            return 1

    expected = {key for key in catalogs[english] if key[3]}
    for path, messages in catalogs.items():
        if path != english:
            expected.update(messages)
    if not expected:
        print("No active application messages found in Qt catalogs.", file=sys.stderr)
        return 1

    failed = False
    plurals = {key for key in expected if key[3]}
    for path, messages in catalogs.items():
        required = plurals if path == english else expected
        for key in sorted(required):
            if messages.get(key):
                continue
            context, source, comment, plural = key
            issue = "unfinished translation" if key in messages else "missing translation"
            details = f" ({comment})" if comment else ""
            if plural:
                details += " [plural]"
            print(f"{path.name}: {issue}: {context} / {source!r}{details}", file=sys.stderr)
            failed = True
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
