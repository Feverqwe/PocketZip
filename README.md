# PocketZip

PocketZip is a two-panel file and archive manager for Windows, macOS and Linux.
Browse archives and disk images as folders, extract selected files, and create
or update 7z and ZIP archives. Switch between simple and expert compression
settings while configuring a new archive.

[Download](https://github.com/Feverqwe/PocketZip/releases) ·
[Issues](https://github.com/Feverqwe/PocketZip/issues) ·
[Security reports](SECURITY.md)

## Run a release

Download the archive for your platform, extract it in full, and keep the
extracted folders together. The release page also provides `SHA256SUMS.txt`
for checking downloads.

| Platform | Open |
| --- | --- |
| Windows x64 | `bin/pocketzip.exe` |
| macOS arm64 (14.4 or newer) | `PocketZip.app` |
| Linux x64 | `bin/pocketzip` |

## Build from source

Use Bash, Git, a C and C++23 toolchain, CMake 3.28 or newer, Ninja, and Python
3.9 or newer. The Qt 6 SDK needs Widgets, Network, Linguist Tools, Remote
Objects, Qt Base translations, and matching Qt GUI private development headers.

- Linux also needs Make, Qt D-Bus, pkg-config, and GIO development files.
- On macOS, the build uses Make and selects Homebrew LLVM by default. To use
  an existing compatible toolchain, set `CC` and `CXX`.
- On Windows, run Bash from an MSVC 19.43 or newer developer environment with
  NMake available.

If CMake cannot find Qt, set `CMAKE_PREFIX_PATH` to the Qt kit directory.
Run the following command in Bash from the repository root. The script prints
the application installation directory.

```sh
./scripts/build-app.sh release
```

See the [release workflow](.github/workflows/release.yml) for the toolchains,
Qt kits and system packages used to build releases.

[License](LICENSE) · [Third-party notices](THIRD_PARTY_NOTICES.md)
