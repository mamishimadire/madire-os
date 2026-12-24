# Third-party assets in Madire OS

Assets (images, fonts, sounds and the like) that Madire OS ships and did not create itself, with each one's licence (AGENTS.md section 11, item 6). Created in 1.2 stage 6, with the first such asset. Third-party software is listed in [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES). This file is at every ISO's root.

## Terminus 4.49.1 (the console font, since 1.2)

| Item | Value |
|---|---|
| What | The bitmap font Terminus, version 4.49.1, by Dimitar Toshkov Zhekov: https://terminus-font.sourceforge.net/ |
| Licence | SIL Open Font License, Version 1.1 (OFL-1.1). The full text: [third_party/terminus/OFL.txt](third_party/terminus/OFL.txt), also at `/third_party/terminus/OFL.txt` on every ISO |
| Copyright | Copyright (C) 2020 Dimitar Toshkov Zhekov, with Reserved Font Name "Terminus Font" |
| Files kept | Eight BDF files of the release package `terminus-font-4.49.1.tar.gz`, unmodified, in `third_party/terminus/` (8×16, 10×20, 12×24 and 16×32, regular and bold), with their SHA-256 ([third_party/terminus/README.md](third_party/terminus/README.md)) |
| How it ships | Converted at build time by Madire's own `scripts/make-font.py` to C arrays of the 256 glyphs of code page 437, linked into the kernel (`madire.kernel`); the regular weight at every size so far. The framebuffer console draws with it |
| Modified Version | The converted font keeps only some glyphs and changes the format, so under the OFL it is a Modified Version: it does not use the Reserved Font Name; no Madire user interface text or boot line calls it "Terminus Font" |
| Not taken | The package's configure files and its Python and JavaScript sources (GPL-2.0-or-later, the package's README, section 7.1) are not used and not kept |

## Inter 4.1 (the interface font, since 1.6a R2)

| Item | Value |
|---|---|
| What | The font Inter, version 4.1, by The Inter Project Authors: https://rsms.me/inter/ |
| Release | `v4.1`, its official release page: https://github.com/rsms/inter/releases/tag/v4.1 (package `Inter-4.1.zip`: https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip) |
| Licence | SIL Open Font License, Version 1.1 (OFL-1.1). The full text: [third_party/inter/OFL.txt](third_party/inter/OFL.txt) (the package's `LICENSE.txt`, unchanged), also at `/third_party/inter/OFL.txt` on every ISO |
| Copyright | Copyright (c) 2016 The Inter Project Authors (https://github.com/rsms/inter) |
| Reserved Font Name | **None declared**: Inter's OFL names no Reserved Font Name, so the name "Inter" is not restricted; the module's file name `madire-ui.font` does not use it either |
| Files kept | Four TTF files of the package's `extras/ttf/`, unmodified, in `third_party/inter/`, each pinned by its SHA-256 (also in `third_party/inter/SHA256SUMS`; [third_party/inter/README.md](third_party/inter/README.md)): `Inter-Light.ttf` `164414f0aacbe98a7e64addc43f7b3bfd2e32f7b90e101feeab227f14c371bda`, `Inter-Regular.ttf` `40d692fce188e4471e2b3cba937be967878f631ad3ebbbdcd587687c7ebe0c82`, `Inter-Medium.ttf` `97ad806f526e41546d46365bb3a393145f75b7b1568913db74549ad8b8dba872`, `Inter-SemiBold.ttf` `78a843fade9d4612a5567302fb595b56976eb5fcebf4fea5a5912d638bafcde3`; `OFL.txt` `262481e844521b326f5ecd053e59b98c8b2da78c8ee1bdbb6e8174305e54935a` |
| How it ships | Never as TTF and never rasterised in the kernel: Madire's own host tool `scripts/make-uifont.c` (around stb_truetype, a build tool only, [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES)) renders the glyphs of code page 437 at build time, at 7 sizes and weights and 4 scales, into the boot module `/boot/madire-ui.font` (4-bit grey glyphs, advances, kerning for ASCII pairs; SHA-256 `7839fc8a629ba1fef9ba93ee70331433d158fae6b2824de634487b1e09edc9bc`, pinned in `third_party/inter/madire-ui.font.sha256`), which Limine loads and the kernel reads in place. Without the module the interface keeps the bitmap font |
| Modified Version | The module keeps only some glyphs, sizes and weights and changes the format, so under the OFL it is a Modified Version, distributed under the OFL with `OFL.txt` |
