# stb_truetype 1.28 (a build tool only)

The TrueType rasteriser that Madire's host tool `scripts/make-uifont.c` uses at build time to turn the Inter TTF files ([../inter/README.md](../inter/README.md)) into the boot module `madire-ui.font` (1.6a R2; docs/plans/1.6.md, C7.2 and the approved change R-5). A third-party library under AGENTS.md section 11, item 2, approved by the owner (2026-12-18, decision Q6 of the desktop refresh design; v1.28 at the commit below approved on 2026-12-19); listed in [THIRD_PARTY_NOTICES](../../THIRD_PARTY_NOTICES).

| Item | Value |
|---|---|
| Upstream | https://github.com/nothings/stb (Sean Barrett) |
| Version | `stb_truetype.h - v1.28` |
| Commit | `9f755b604db3492df2cbeb39bf84b81e3e3932e3` (2026-11-12, "update version numbers"; the last commit that changed `stb_truetype.h` on 2026-12-19) |
| File | `stb_truetype.h`, 209182 bytes, SHA-256 `428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f`, unmodified (https://raw.githubusercontent.com/nothings/stb/9f755b604db3492df2cbeb39bf84b81e3e3932e3/stb_truetype.h) |
| Licence | MIT License or public domain (Unlicense), at the user's choice; **Madire OS uses it under the MIT License** (`LICENSE` here quotes it) |

**Never in the kernel.** Only the host tool includes it; no kernel source includes it and no kernel object refers to it (a part static check: no `stbtt_` symbol in `madire.elf` or any kernel object). `SHA256SUMS` holds its hash; `scripts/make-uifont.c` is built only after the hash is checked.
