# PocketZip

PocketZip is a two-panel file and archive manager for Windows, macOS and Linux.
It opens archives and disk images as folders and creates and updates 7z and ZIP archives.

The archive creation dialog offers a simple view for everyday use and an expert
view for detailed compression settings. Both views work with the same draft.

[Download](https://github.com/Feverqwe/PocketZip/releases) ·
[Issues](https://github.com/Feverqwe/PocketZip/issues) ·
[Security reports](SECURITY.md)

## Run a release

Extract the full release archive and keep its folders together.

| Platform | Open |
| --- | --- |
| Windows x64 | `bin/pocketzip.exe` |
| macOS arm64 | `PocketZip.app` |
| Linux x64 | `bin/pocketzip` |

## Build from source

Use a C and C++23 toolchain, CMake 3.28 or newer, Ninja, Python 3.9 or newer,
and a Qt 6 SDK with Widgets, Linguist Tools, Remote Objects, and the matching
Qt GUI private development headers. Linux also needs Qt D-Bus, pkg-config,
and the GIO development files.

If CMake cannot find Qt, set `CMAKE_PREFIX_PATH` to the Qt kit directory.
Run the following command in Bash from the repository root. The script prints
the application installation directory.

```sh
./scripts/build-app.sh release
```

See the [release workflow](.github/workflows/release.yml) for the toolchains and
system packages used to build releases.

[License](LICENSE) · [Third-party notices](THIRD_PARTY_NOTICES.md)
