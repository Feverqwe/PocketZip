<h1 align="center">
  <img src="resources/pocketzip.png" width="88" alt=""><br>
  PocketZip
</h1>

<p align="center">
  <strong>Open archives like folders.</strong><br>
  A free, open-source archive manager for <strong>macOS, Windows and Linux</strong><br>
  Available in 8 languages
</p>

<p align="center">
  <a href="https://github.com/Feverqwe/PocketZip/releases"><strong>Download PocketZip ↓</strong></a>
  · <a href="#what-can-i-open">Supported formats</a>
  · <a href="#quick-start">Quick start</a>
</p>

Browse ZIP, 7z, RAR 5 and TAR archives and extract only the files you need.
PocketZip also lets you explore disk images, read Time Machine backups
and mount file systems as read-only drives.

![PocketZip on macOS browsing Iceland.zip with Northern lights.jpg selected for extraction to the Travel journal folder](docs/pocketzip-screenshot.png)

## Work with files inside archives

- **Preview before extracting.** Select a file and press <kbd>Space</kbd>
  to read a text file or inspect binary data in hex.
- **Edit nested archives.** Open a document from a 7z archive inside a ZIP
  in your usual editor, save your changes and confirm the update in PocketZip.
  If both archives are writable, PocketZip updates both for you.
- **Copy files between archives.** Open the source and destination side by
  side and copy just the files you want. PocketZip handles the extraction
  and repacking.
- **Protect file names too.** When creating a password-protected 7z archive,
  encrypt the file names so the file list stays private.

## What can I open?

| Source | Examples |
| --- | --- |
| **Archives** | ZIP, 7z, RAR 5, TAR, CPIO, including nested archives |
| **Compressed files** | Gzip, XZ, Bzip2, Zstandard, LZ4, Brotli |
| **Disk images and virtual disks** | DMG, ISO, VHDX, QCOW2, Apple sparse images and sparse bundles |
| **File systems** | APFS, HFS+, NTFS, exFAT, FAT, ext4, Btrfs, XFS, F2FS, SquashFS |

### Mount an archive or file system as a drive

Open an archive or file system and choose **Tools → Mount read-only…**.
Browse it in Finder, File Explorer or your Linux file manager, and open files
in your usual apps. If you only need one folder, mount just that folder.

### Read ext4 on macOS or APFS on Windows and Linux

Connect an external drive and unmount its volumes.
Choose **File → Open device…** to browse a supported partition and copy
files without installing a file system driver or imaging the entire disk.
Direct device access is experimental and read-only.

### Open DMG files and browse Time Machine backups

Open supported encrypted DMG and sparse images with their password.
For a compatible Time Machine `.sparsebundle` on a mounted network share,
PocketZip reads data as you browse. You can copy individual files without
downloading the entire backup. Some historical snapshots may be unavailable.

### Retrieve files from damaged archives and images

If a ZIP is incomplete or part of a sparse bundle is damaged, PocketZip
can offer to open it read-only. Copy out the files that are still readable
and check them before use. Some files may be missing or incomplete.

### Create ZIP and 7z archives

Choose compression settings, add files to an existing archive or split
a large archive into smaller volumes. Test it before sharing or
compare file checksums after a transfer.

## Quick start

[Download the release for your platform](https://github.com/Feverqwe/PocketZip/releases)
and extract the entire package. Keep the extracted files and folders together.

| Platform | Requirements | Launch |
| --- | --- | --- |
| **macOS** | Apple silicon, macOS 14.4 or later | `PocketZip.app` |
| **Windows** | x64 | `pocketzip.exe` |
| **Linux** | x64 | `bin/pocketzip` |

To verify your download, compare its SHA-256 checksum with the entry in
`SHA256SUMS.txt` on the release page.

Use **Tools → Check for Updates…** to install a newer GitHub release. Enable
**Check for Updates Automatically** under **Settings → General** to check once
a day while PocketZip is open. Updates require your confirmation and write
access to the folder containing the extracted release. PocketZip restarts after installation
and keeps the previous copy in a hidden update folder next to the installation.

<details>
<summary>System requirements for mounting and direct device access</summary>

- **macOS** uses the built-in SMB client for mounting. Direct disk access
  may require Full Disk Access for PocketZip.
- **Windows** requires Windows 11 24H2, Windows Server 2025 or later for
  mounting. Approve the administrator prompt with the same account that
  runs PocketZip.
- **Linux** requires CIFS support and `mount.cifs` for mounting, and UDisks2
  for direct device access. A system authorization agent is required.

</details>

## Build from source

<details>
<summary>Show prerequisites and build instructions</summary>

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

</details>

---

[Report an issue](https://github.com/Feverqwe/PocketZip/issues) ·
[Report a security vulnerability](SECURITY.md) ·
[MIT license](LICENSE) · [Third-party notices](THIRD_PARTY_NOTICES.md)
