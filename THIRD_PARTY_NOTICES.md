# Licenses and third-party notices

The root [MIT license](LICENSE) covers original project work unless a file or
component specifies another license. It does not relicense imported or adapted
sources. Retain their copyright and license notices when redistributing them.

| Component | License and source information |
| --- | --- |
| libsmb2 server research fork | [LGPL-2.1-or-later](third_party/libsmb2/LICENCE-LGPL-2.1.txt), original per-file notices and [component terms](third_party/libsmb2/COPYING). Local protocol/transport changes retain that license. |
| Read-only F2FS module | GRUB [GPL-3.0-or-later](third_party/grub/COPYING), f2fs-tools selected helpers under their [LGPL-2.1 option](third_party/grub/f2fs-tools-COPYING), retained Samsung/Google/FSF notices; combined module GPL-3.0-or-later. Reused 7-Zip ABI support retains LGPL notices. No unRAR or GPL-2.0-only reader code is linked into this module. |
| Official lzlib and read-only Lzip module | Antonio Diaz Diaz's [BSD terms](third_party/lzlib/COPYING); adapted example permits unrestricted copying, distribution and modification. Reused native boundary retains LGPL notices; combined module GPL-2.0-only. |
| Official LZ4 library and modern Frame module | Library: [BSD-2-Clause](third_party/lz4/lib/LICENSE). Native stream loop adapts Yann Collet's GPL-2.0-or-later CLI; combined module GPL-2.0-only, [GPL text](third_party/linux/LICENSES/preferred/GPL-2.0). Reused 7-Zip/7-Zip-zstd sources retain LGPL notices. The official raw decoder also serves legacy LZ4, EROFS and SquashFS. |
| Linux legacy LZ4/lzop and composite initramfs module | GPL-2.0-only as a combined module; [GPL text](third_party/linux/LICENSES/preferred/GPL-2.0) and retained Linux wrapper/decoder notices. Reused SDK CPIO, gzip, bzip2, LZMA, XZ and Zstd sources retain their [7-Zip notices](third_party/7zip/License.txt); Raw LZ4 uses the [official BSD-2-Clause library](third_party/lz4/lib/LICENSE). The separate module contains no unRAR implementation. |
| Linux MSDOS nested partition module | GPL-2.0-only as a combined module; [license text](third_party/linux/LICENSES/preferred/GPL-2.0) and retained Linux partition-reader notices. Reused 7-Zip handler, FAT probe and stream/ABI sources retain their LGPL notices. The separate module contains no unRAR implementation. |
| 7-Zip sources, adapted UI, language files, help and resources | [7-Zip license](third_party/7zip/License.txt): LGPL-2.1-or-later, public domain and the listed BSD exceptions; RAR decoder code also carries the unRAR restriction. See the [source baseline](docs/upstream-baseline.json). |
| Read-only exFAT/TexFAT module and its Linux adaptation | GPL-2.0-or-later; [license text](third_party/linux/LICENSES/preferred/GPL-2.0), retained SPDX notices. |
| GRUB XFS read-only module | GPL-3.0-or-later; Free Software Foundation notices, [GPL text](third_party/grub/COPYING). Reused 7-Zip ABI/stream/CRC32C code retains LGPL-2.1-or-later terms. The separate module contains no unRAR or GPL-2.0-only Linux implementation. |
| Linux-derived FAT compatibility module | GPL-2.0-only; [license text](third_party/linux/LICENSES/preferred/GPL-2.0), retained FAT/NLS notices. The separate module reuses the LGPL 7-Zip handler and archive ABI; it contains no unRAR implementation. |
| Linux ext2/3/4, fs-verity and fscrypt read module | GPL-2.0-only as a combined module; [GPL text](third_party/linux/LICENSES/preferred/GPL-2.0), retained filesystem, Google, Linaro, ARM, Intel, IBM, Vitaly Chikunov, Kenneth MacKay, Free Software Foundation, Martin Willi, Jason A. Donenfeld/Andrew Moon, Red Hat and other per-file crypto notices. The original GPL-2.0-or-later crypto libraries retain their terms; GNU MPI's mixed-word arithmetic header retains its [LGPL-2.0-or-later terms](third_party/linux/LICENSES/preferred/LGPL-2.0). ECC arithmetic retains its BSD-2-Clause terms and full per-file notices. Dual-licensed Poly1305, Streebog and signature test vectors are used under their GPL options. ASN.1 schemas retain IETF attribution and [BSD-3-Clause terms](third_party/linux/LICENSES/preferred/BSD-3-Clause). Reused LGPL 7-Zip archive/stream sources retain their notices. The separate module contains no unRAR implementation. |
| Linux NTFS3 read module and LZNT1/LZX/XPRESS decoders | GPL-2.0-only as a combined module; [license text](third_party/linux/LICENSES/preferred/GPL-2.0), retained Paragon Software and Eric Biggers notices. The original LZX/XPRESS library remains GPL-2.0-or-later. The separate format module reuses LGPL 7-Zip archive/stream sources and contains no unRAR implementation. |
| Linux HFS/HFS+ read module | GPL-2.0-only as a combined module; [license text](third_party/linux/LICENSES/preferred/GPL-2.0), retained Paul H. Hargrove, Brad Boyer/Ardis and ARDI notices. Reused 7-Zip archive sources retain LGPL notices; LZFSE/LZVN retains [Apple/Igor Pavlov BSD terms](third_party/lzfse/LICENSE). The separate module contains no unRAR implementation. |
| Linux ISO/Rock Ridge/zisofs read module | GPL-2.0-only as a combined module; [license text](third_party/linux/LICENSES/preferred/GPL-2.0), retained Eric Youngdale/Linus Torvalds/H. Peter Anvin/Gordon Chaffee notices, Acorn attribution to Matthew Wilcox, NLS attribution to Wolfram Pienkoss and the Unicode Organization. Official zlib retains Mark Adler/Jean-loup Gailly attribution and [zlib terms](third_party/zlib/LICENSE). The retained Linux packed-size bound keeps its [original zlib notice](third_party/linux/zlib-LICENSE.txt). Reused 7-Zip archive/stream sources retain LGPL notices. The separate module contains no unRAR implementation. |
| Linux-derived EROFS read module | GPL-2.0-only; [license text](third_party/linux/LICENSES/preferred/GPL-2.0). LZ4 retains its [upstream notices](third_party/lz4/lib/LICENSE). MicroLZMA uses liblzma from XZ Utils, copyright the XZ Utils authors and contributors, under [0BSD](third_party/xz/COPYING.0BSD); individual files retain their author attribution. Reused 7-Zip decoder/ABI sources retain their notices. The separate module contains no unRAR implementation. |
| Linux-derived Btrfs read module | [GPL-2.0 text](third_party/linux/LICENSES/preferred/GPL-2.0), [UAPI exception](third_party/linux/LICENSES/exceptions/Linux-syscall-note). Linux LZO and BLAKE2b retain their original notices; generic inflate retains the [zlib terms](third_party/linux/zlib-LICENSE.txt). Reused 7-Zip decoder/ABI sources retain their notices. The separate module contains no unRAR implementation. |
| Brotli decoder and 7-Zip codec adaptation | [Brotli MIT license](third_party/brotli/LICENSE) and [7zip-zstd LGPL notice](third_party/brotli/7zip-zstd-LICENSE.txt). |
| Shared Zstandard encoder/decoder and XXHash | [libzstd BSD license](third_party/zstd/LICENSE), retained 7-Zip framing notices and [7-Zip-zstd LGPL encoder adapter notice](third_party/zstd/7zip-zstd-LICENSE.txt). |
| Lhasa decoders for LH1 and PMarc | [Lhasa ISC license](third_party/lhasa/COPYING.md), copyright Simon Howard and contributors. |
| wimlib LZX encoder | [LGPL-2.1-or-later](third_party/wimlib/COPYING.LGPL), copyright Eric Biggers and contributors. Portions use the MIT license as marked in the sources. |
| Shared zlib inflate and Adler32 | Mark Adler/Jean-loup Gailly attribution and [zlib terms](third_party/zlib/LICENSE); used by filesystem modules and the native SDK zlib wrapper. |
| Shared liblzma CRC32/CRC64 | XZ Utils authors and contributors, [0BSD](third_party/xz/COPYING.0BSD); Linux/LZOP checksums use CRC32, SDK and native XZ/hash consumers use CRC64. |
| Shared CRC32C | Igor Pavlov's 7-Zip VHDX checksum bodies, LGPL-2.1-or-later; shared by VHDX, XFS and Linux filesystem modules. See the [license](third_party/7zip/DOC/copying.txt). |
| Shared AES key/block primitives | Igor Pavlov's public-domain 7-Zip SDK AES; existing GPL Linux modes and local adapters retain their licenses. |
| Release, packaging and Qt setup tooling | GPL-2.0-or-later; [retained notice and provenance](#tooling-notice), [GPL text](third_party/linux/LICENSES/preferred/GPL-2.0). |
| Lucide command/navigation icons | SVG geometry adapted to native Qt paths; [ISC and Feather MIT notices](third_party/lucide/LICENSE). |
| QHexView | [v5.1.4 source](https://github.com/Dax89/QHexView/tree/8893881350ea1d0bb0deafb7ae4a700e8de6683f), copyright Dax89, [MIT license](third_party/qhexview/LICENSE). |
| efsw | [1.7.5 source](https://github.com/SpartanJ/efsw/tree/28c417b3ae451558b57a7edb5a6cb323468bf314), copyright Martín Lucas Golini, [MIT license](third_party/efsw/LICENSE). PocketZip enables Linux attribute-change notifications and identifies remote macOS mounts using `MNT_LOCAL`. |

Qt and other runtime dependencies keep their own licenses.
The linked Qt Remote Objects module uses Qt's LGPL-3.0 licensing option
(with its other available licenses retained in the SDK). Its matching source is
available from the [official Qt repository](https://github.com/qt/qtremoteobjects/tree/v6.12.1).
The QCOW/QCOW2 reader also uses QEMU read-side code under the
[retained MIT notice](third_party/qemu/LICENSE).
PocketZip includes Qt Base translations from the matching SDK. The official
[Qt Translations archive](https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/qttranslations-everywhere-src-6.12.1.tar.xz)
is available upstream.
Runtime packages include dependency notices. The repository's MIT license alone does not
describe the licensing of an entire binary distribution.

The release filesystem libraries keep GPL-2.0-only code separate from the
GPL-3.0-or-later GRUB readers. The GPLv2 library includes the Brotli integration
facade under its GPL-2.0-or-later terms. The underlying Google decoder retains
its MIT license and the adapter retains the notices listed above. The separate
RAR library retains the original LGPL and unRAR notices.

## Encrypted Apple disk images

The encrypted DMG format module includes adapted apfs-fuse code by Simon Gander,
licensed under GPL-2.0-or-later. The [original license](third_party/apfs-fuse/LICENSE)
is retained with the source. Existing 7-Zip primitives retain their notices.

The sparseimage mapping also adapts apfs-fuse. Sparsebundle band iteration adapts
C code by Tor Arne Vestbø and Jief Luce under
[BSD-2-Clause](third_party/sparsebundlefs/LICENSE).

## Tooling notice

Release and packaging tools, including Qt installation and source retrieval, use
adaptations from [htopQt](https://github.com/Feverqwe/htop-qt-ai-driven.git),
commit `f57b93a72d765f738a6b779b4b3c94e16c0ef64a`.

Retained source project notice:

> htopQt is distributed under the GNU General Public License, version 2 or later.
> The full license text is in third_party/htop/COPYING.
>
> Upstream htop copyright notices and licenses are preserved in third_party/htop.
> Original project glue is licensed under GPL-2.0-or-later.
> Qt and other dependencies retain their respective licenses.

Paths in that notice refer to the source project. This repository retains the
[GPL version 2 text](third_party/linux/LICENSES/preferred/GPL-2.0).
The notice applies to borrowed tooling and its adaptations, not to all PocketZip
sources.
