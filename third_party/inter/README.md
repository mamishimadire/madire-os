# Inter 4.1 (pinned TTF files)

The interface font of Madire OS (1.6a R2; docs/plans/1.6.md, C7.2 and the approved change R-5). An asset under AGENTS.md section 11, item 6; listed in [THIRD_PARTY_ASSETS.md](../../THIRD_PARTY_ASSETS.md) and [THIRD_PARTY_NOTICES](../../THIRD_PARTY_NOTICES).

| Item | Value |
|---|---|
| Upstream | https://rsms.me/inter/ (repository: https://github.com/rsms/inter) |
| Release | `v4.1` (16 Nov 2024; the latest release on 19 Dec 2026): https://github.com/rsms/inter/releases/tag/v4.1 |
| Package | `Inter-4.1.zip`, 33,707,794 bytes: https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip |
| How the files were taken | on 2026-12-19, by HTTP range requests on that URL: the zip's central directory, then each entry below; each entry inflated and checked against the zip's own CRC-32 and size, then hashed (the zip's own SHA-256 is not recorded: the whole package was not downloaded) |
| Licence | SIL Open Font License 1.1 (the package's `LICENSE.txt`, kept here unchanged as `OFL.txt`) |
| Copyright | "Copyright (c) 2016 The Inter Project Authors (https://github.com/rsms/inter)" (`OFL.txt`) |
| Reserved Font Name | **none declared**: `OFL.txt`'s copyright line names no Reserved Font Name |

**Files taken from the package, unmodified:**

| File | Zip entry | CRC-32 | Size | SHA-256 |
|---|---|---|---|---|
| `Inter-Light.ttf` (300) | `extras/ttf/Inter-Light.ttf` | `3c3dc4c1` | 412844 | `164414f0aacbe98a7e64addc43f7b3bfd2e32f7b90e101feeab227f14c371bda` |
| `Inter-Regular.ttf` (400) | `extras/ttf/Inter-Regular.ttf` | `8c2b41a6` | 411640 | `40d692fce188e4471e2b3cba937be967878f631ad3ebbbdcd587687c7ebe0c82` |
| `Inter-Medium.ttf` (500) | `extras/ttf/Inter-Medium.ttf` | `0b6a507a` | 417300 | `97ad806f526e41546d46365bb3a393145f75b7b1568913db74549ad8b8dba872` |
| `Inter-SemiBold.ttf` (600) | `extras/ttf/Inter-SemiBold.ttf` | `b7fd6f76` | 419744 | `78a843fade9d4612a5567302fb595b56976eb5fcebf4fea5a5912d638bafcde3` |
| `OFL.txt` | `LICENSE.txt` | `b66ad2d4` | 4380 | `262481e844521b326f5ecd053e59b98c8b2da78c8ee1bdbb6e8174305e54935a` |

`SHA256SUMS` holds the same hashes; `scripts/make-uifont.c` refuses a file whose hash differs.

**How it ships.** Never as TTF and never rasterised in the kernel: Madire's own host tool `scripts/make-uifont.c` (built with the host compiler around [stb_truetype](../stb_truetype/README.md), a build tool only) renders the glyphs at build time into the boot module `madire-ui.font` (4-bit grey glyphs, advances, kerning; its format in `kernel/display/ui_font_aa.h`), loaded by Limine and read in place by the kernel. The module keeps only some glyphs, sizes and weights and changes the format, so under the OFL it is a Modified Version, distributed under the OFL with `OFL.txt` (at `/third_party/inter/OFL.txt` on every ISO). Inter declares no Reserved Font Name, so the name is not restricted; the module's file name `madire-ui.font` does not use it either.
