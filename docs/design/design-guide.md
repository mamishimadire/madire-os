# Madire Design Guide v0.3

**Versions:** v0.1 (Madire OS 1.2, stage 1): colours, fonts, spacing and shapes, icons, layout and display scaling, the tagline. v0.2 (Madire OS 1.3, stage 0): the desktop: the window chrome (active and inactive, the close button's states), menus (the M menu and the right-click menu), the confirmation dialog, the taskbar and its clock, the desktop's hint line, the Calculator's layout, the icon list for 1.3, six new colour tokens (four sampled from the mockup on 2026-10-24, two derived), and the contrast table (section 12: every text and icon colour against each background it appears on, computed; the stage 4 checks follow it). The contrast table changed four draft choices before adoption: the M inside controls stays in `accent` (as v0.1), a selected menu row and the open M button carry a 2 dp `accent` bar, a pressed Calculator key fills with `accent`, and no text may sit on a curve's core. Written clean-room: from the owner's mockup (below) and Madire's own 1.1 and 1.2 artwork, with published human interface guidelines read for ideas only ([references.md](../references.md)). **Amended in 1.3 stage 3b (the owner):** the desktop shows the M logo alone, at the splash's place, with no wordmark, tagline or hint line (section 6), and section 12's wallpaper text rows apply to the splash only. **Amended in 1.3 stage 4a (the owner's answers of 2026-10-29):** the About window's footer (the tagline) in the console font (section 3), its Mode value "Live (memory only)", values cut with "..." to their column, its M, wordmark and footer centred (section 8); the window drag's clamp, and a click on the empty desktop leaving no window focused (sections 6 and 8). No colour pair was added: section 12 is unchanged. **Amended in 1.3 stage 5:** three derived tokens for the Restart dialog's button states (sections 2, 9, 12); section 12's `surface.active` row reworded for the M button's hover; the menus', the dialog's and the M button's layout and behaviour details chosen while implementing them, approved by the owner (sections 9 and 10). **Amended at the 1.3 checkpoint (the owner):** the Calculator is skipped in 1.3 (sections 1, 5, 8 and 12): its icons and key styles stay, drawn and checked since 1.3 stage 2 and unused in 1.3; its layout is kept as a starting point for the later Madire Calculator, a user-space app. **Amended in Madire OS 1.5 stage 8 (the owner's decisions, docs/plans/1.5.md, C4):** four icons (minimise, maximise, restore, power; section 5); the title bar's minimise and maximise (restore) buttons, minimised and maximised windows and the double click on a title bar (section 8); the power dialog and the M menu's Power... row with the power icon (section 9, which since 1.5 stage 6 describes the power dialog); the taskbar's window buttons and Alt+Tab (section 10); three icon rows in section 12 (`text` on `surface.bar`, `surface.hover` and `accent.pressed`). **Amended in Madire OS 1.5 stage 9 (C4):** resizing by the edges and corners (section 8); no new colour pair. **Amended in Madire OS 1.5 stage 9b (C4, item (6)):** snapping (section 8); the Super key and the window shortcuts (section 10); no new colour pair. **Amended in Madire OS 1.5 stage 18a (the owner, 2026-12-12):** section 18, text selection and the text clipboard as built in stage 15d (section 13's "No text selection in 1.5" corrected), and the Console window's 16 colours (the VGA palette with the logo's gradient slots); no new token. **v0.3 (Madire OS 1.6a, the desktop refresh, the owner, 18 Dec 2026; [plans/1.6.md](../plans/1.6.md) C7):** the Dark palette v2 (sections 2 and 12); depth: soft shadows and translucent panels (section 2); Inter as the interface font (section 3); spacing and radius tokens, rounded corners everywhere, the floating taskbar (section 4); the logo at every size from `kernel/logo.c` (section 5); the window frame and headers (section 8); the M panel and the App grid (section 9); the taskbar, magnify and the two-line clock (section 10); section 19 (Light) in S4b, with the accents and the backgrounds in S4c; the child menus in D2. As built at 1.6a's end (2 Jan 2027); part 2 of the refresh (1.6c) goes on from here. Sources: the owner's concept image and HTML, read for values only; Madire's own drawings throughout.

This guide sets how Madire OS looks. Every graphical part of Madire follows it; a change to it is a design change, raised before it is implemented ([AGENTS.md](../../AGENTS.md), section 2). Its values become code in one place, `kernel/display/tokens.h` (added in 1.3 stage 2; [plans/1.2.md](../plans/1.2.md) had planned it for its stage 5, where it was not made), which a static check keeps equal to the tables below; the same check keeps the colour constants of `wallpaper_core.h` and `pointer_core.h`, which predate it, equal to their tokens until 1.3 stage 3 moves them onto it.

## 1. The reference mockup

| Item | Value |
|---|---|
| File | `Designer (2).png`, kept locally by the owner, **not in the repository** |
| SHA-256 | `6d3c1463d195c7106c5ecc2a86c068db6308d24713c2c535c3653b2a74c1762d` |
| Size | 1536×1024 pixels |
| Origin | Designed by the owner, generated with Microsoft Designer from the owner's prompts; local design reference only, not in the repo, never shipped or copied into Madire artwork |

This guide holds only colour values sampled from the mockup and a written description of its layout. No pixel of it is copied into any asset, reference renderer, test or document. Its M, its text and its taglines are inspiration only: Madire's logo is `kernel/logo.c`'s four strokes, its wordmark the 1.1 capsule letterforms (`scripts/make-wallpaper.py`), its tagline section 7's.

**The mockup's layout, in words.** A dark navy desktop, brighter towards the upper centre, crossed by thin glowing blue curves that sweep from the lower left up to the right. In the centre, a large M in a cyan-to-deep-blue gradient, the spaced capitals "MADIRE OS" below it, and a widely spaced tagline in small capitals under that. A narrow top bar (the name at the left; volume, display, date and time at the right) and a bottom taskbar (the M button in a highlighted square, then pinned app icons). A column of desktop icons at the left (Home, Files, Web, Terminal, Settings) and Trash at the lower right. Above the taskbar at the left, an open menu panel: a header with the logo and name, rows with an icon, a label and a chevron, a divider, then Shut Down. At the upper right, an About window: a title bar with an icon, the title and minimise and close buttons; a body with the logo, the wordmark, a two-column list of labels and values, a divider and a footer line. The panels are near-black navy with a one-pixel lighter edge and slightly rounded corners; the pointer is a white arrow with a dark outline. The mockup appears to be drawn at about 125 % (its taskbar is about 52 px high, the guide's 40 dp at 125 %).

**What 1.2 took from it** (decision 18 of the 1.2 plan): the wallpaper's composition and colours, the centred logo, wordmark and tagline, and the splash. **What 1.3 takes** ([plans/1.3.md](../plans/1.3.md)): the bottom taskbar with the M button (the clock at the taskbar's right end instead of a top bar), the menu panel's style for the M menu (About, Console, Restart) and the right-click menu, the About window's style, a Console window in the same style (a Calculator window was planned too; skipped at the 1.3 checkpoint). **Not in 1.3:** the Calculator, the top bar, the desktop icons, the pinned app icons, the minimise button, Web, Settings, Files, Shut Down, the volume and display indicators.

## 2. Colours

Each token was **sampled** from the mockup (the average of a flat area, or the brightest pixel of a glow or a line) and compared with the **provisional** value of the 1.2 scope report (taken from the 1.1 wallpaper). The **adopted** column is the value in force. Contrast ratios are computed in section 12.

| Token | Provisional (1.1 wallpaper) | Sampled (mockup) | Adopted | Use |
|---|---|---|---|---|
| `bg.deep` | `#0B1220` | `#011239` (flat area, upper left) | `#011239` | wallpaper base, splash fill |
| `bg.base` | `#0F2A4A` | `#012060` (upper centre); `#011A4C` (lower right) | `#012060` | the wallpaper's brightest area (upper centre) |
| `bg.low` | – | `#011A4C` | `#011A4C` | the wallpaper's lower area |
| `surface` | `#131D30` (proposed) | `#081123` (taskbar); `#0C182A` (menu panel) | `#0C182A` | menus, window bodies |
| `surface.bar` | – | `#081123` | `#081123` | the taskbar |
| `surface.window` | – | `#0A1325` (About window body and title bar) | `#0A1325` | window body and title bar |
| `surface.active` | `#1A2740` (proposed, raised) | `#112447` (the taskbar's M button cell) | `#112447` | the active or pressed taskbar cell, a selected menu row |
| `border` | `#2A3A55` (proposed) | `#1F2B40` (About divider); `#171F37` (menu divider); `#193050` (window edge) | `#1F2B40` | dividers |
| `accent` | `#1E90FF` | `#2987F3` (the UI's blue icons) | `#2987F3` | focus, selection and its bars, the M inside controls, the primary button |
| `accent.glow` | `#22D3EE` | `#029FF8` (the curves' blue core) | `#029FF8` | the glowing curves |
| `accent.light` | – | `#64F2F9` (the logo gradient's light end) | `#64F2F9` | the logo's light end, curve highlights |
| `accent.deep` | – | `#023CA1` (the logo gradient's deep blue) | `#023CA1` | the logo's deep end |
| `glow.hot` | – | `#FDFCFD` (the brightest point of a curve) | `#FDFCFD` | the hottest point of a curve's glow only |
| `text` | `#E6EDF3` | `#FAF7FE`–`#FEFBFF` (brightest pixels of the wordmark, menu labels and window text) | `#FAF9FE` | primary text, line icons |
| `text.muted` | `#8B9BB4` | not measurable (the thin tagline and footer text: their brightest pixels are anti-aliasing peaks, `#F4F4F7`–`#FBF8FD`) | `#8B9BB4` (kept) | secondary text, the tagline, an inactive window's title |
| `danger` | `#F05252` (proposed) | – | `#F05252` | errors; the close button's hover fill |
| `success` | `#22C55E` (proposed) | – | `#22C55E` | success |
| `warning` | `#F5A524` (proposed) | – | `#F5A524` | warnings |

**New in v0.2** (sampled on 2026-10-24 from the same file, its SHA-256 checked first; single pixels across each one-pixel line, read with a standard-library PNG reader outside the repository; only the numbers are kept):

| Token | Sampled (mockup) | Adopted v0.2 | Use |
|---|---|---|---|
| `border.window` | the About window's edge: `#193050` (right edge, x 1507), `#18345C` (left edge, x 1083) | `#193050` | the one-pixel edge of the **active** window (the value v0.1 already recorded as "window edge") |
| `border.inactive` | – (the mockup shows one window only, so no inactive edge can be sampled) | `#171F37` | the one-pixel edge of an **inactive** window: v0.1's sampled menu divider, darker and greyer than `border.window`. **Derived, not sampled from an inactive window** |
| `border.panel` | the menu panel's edge: `#182336` (left edge, x 11) | `#182336` | the one-pixel edge of a menu panel |
| `surface.bar.edge` | the taskbar's top line: `#14213F` (y 971) | `#14213F` | the one-pixel line along the taskbar's top |
| `danger.pressed` | – | `#C04141` | the close button while pressed: `danger` with each channel × 0.8 (rounded down). **Derived** |
| `text.on.accent` | – | `#011239` (= `bg.deep`) | the primary button's label on `accent` |

**New in 1.3 stage 5** (derived; the mockup is static):

| Token | Adopted | Use |
|---|---|---|
| `accent.hover` | `#5EA5F6` | the primary button on hover: each `accent` channel c → c + (255 − c) / 4, rounded down. **Derived** |
| `accent.pressed` | `#206CC2` | a dialog button while pressed (primary and secondary): `accent` × 0.8, rounded down (as `danger.pressed`). **Derived** |
| `surface.hover` | `#173C72` | the secondary button on hover: each `surface.active` channel moved 1/4 of the way to `accent`, rounded down. **Derived** |

**The Dark palette v2 (v0.3, 1.6a R3)** (the desktop concept's palette; [plans/1.6.md](../plans/1.6.md), C7.3). A token listed here and in a table above takes **this table's value**; the tables above keep the 1.2 values, which the splash, the wallpaper and the pointer still use (their 13 colour constants are frozen at them: `wallpaper_core.h`, `pointer_core.h`). Every other token keeps its value.

| Token | Before (1.2) | Adopted v0.3 | Use |
|---|---|---|---|
| `surface.window` | `#0A1325` | `#111B2E` | window body, title bar and header; at rest blended with the wallpaper at 0.72 (section 4) |
| `border` | `#1F2B40` | `#22304A` | dividers |
| `accent` | `#2987F3` | `#1E90FF` | focus, selection marks, the primary button, icons. **Never as text on a window** (on a translucent one it reaches only 4.39:1) |
| `text` | `#FAF9FE` | `#E6EDF3` | primary text, line icons |
| `text.muted` | `#8B9BB4` | `#9AA9C0` | secondary text, an inactive window's title |
| `text.on.accent` | `#011239` | `#04121F` | the primary button's label on `accent` |
| `accent.hover` | `#5EA5F6` | `#56ABFF` | the primary button on hover: each `accent` channel c → c + (255 − c) / 4, rounded down. **Derived** |
| `accent.pressed` | `#206CC2` | `#166CBF` | a dialog button while pressed: `accent` × 0.75, rounded down (× 0.8 left `text` below 4.5:1). **Derived** |
| `surface.hover` | `#173C72` | `#143F75` | the secondary button and a title-bar button on hover: each `surface.active` channel moved 1/4 of the way to `accent`, rounded down. **Derived** |
| `text.muted2` | – | `#8B9BB4` | sidebar section headings, the status line |
| `accent.2` | – | `#22D3EE` | the desktop selection plate's edge; the desktop's box-selection band (1.6a S4c) |
| `text.selected` | – | `#5CB8FF` | the selected sidebar row's label (its icon keeps its tint) |
| `surface.side` | – | `#0D1626` | Files' sidebar and path field; blended like `surface.window` |
| `switch.off` | – | `#5B6B84` | a switch that is off (drawn from 1.6a S4c) |
| `disabled` | – | `#5B6B84` | a control that cannot be used now (Back and Forward with nowhere to go); exempt from the contrast rule |
| `text.on.danger` | – | `#FFFFFF` | the close glyph on `danger` and `danger.pressed` |
| `danger.text` | – | `#F36D6D` | error text on a window (Files' status line) |
| `icon.tint.folder` | – | `#3BA7FF` | the folder icon; the sidebar's folder places (Desktop to Videos) |
| `icon.tint.home` | – | `#22D3EE` | the home icon (`accent.2`'s value, named for the icon); the sidebar's Home |
| `icon.tint.trash` | – | `#8B9BB4` | the Trash icon; the sidebar's Trash |
| `icon.tint.page` | – | `#C9D4E3` | the document icon |
| `row.sel` | – | `#102B4C` | the selected sidebar row: `accent` at 0.18 (46/256) over `surface.side`, rounded down. **Derived, opaque** (so translucency never changes its contrast) |
| `cell.sel` | – | `#133257` | a selected grid cell or list row: `accent` at 0.20 (51/256) over `surface.window`, rounded down. **Derived, opaque** |

**The icon tints (1.6a R3, the owner's decision, 2026-12-25):** one flat tint per icon kind wherever the icon appears (the desktop, the Files list, grid and sidebar, selected or not); emblems, lines, badges and the desktop icons' 1 dp `bg.deep` edge are kept. This PC, the disk, the memory and the CD drive have no tint: their bodies keep `text` (`text.muted` for the disc), in the sidebar and the This PC tree too. Every tint passes 3:1 on every background it lies on (section 12).

Other numbers read on 2026-10-24, for the record: the About title bar averages `#0B1426` and its body `#0B1527` (v0.1's `surface.window` `#0A1325` kept); the About divider `#1F2B40` (= `border`); the menu header's divider `#1A273B` and the divider above Shut Down `#151F34` (v0.1's menu divider `#171F37` lies between them; dividers keep `border`); the close and minimise glyphs, the chevrons and the About window's labels peak at `#F7F3FB`–`#FCFAFE` (= `text`); the M button's cell `#132654`/`#102349` (v0.1's `surface.active` `#112447` kept). The mockup is static, so **no hover or pressed state can be sampled**: every hover and pressed colour below is chosen, and says so.

**Contrast:** computed for every pair in use in section 12. **Rule:** text needs at least 4.5:1 against its background; large text (at least 18 dp, or 14 dp bold) at least 3:1; icons and other non-text interface parts (a control's identifying graphic, a focus ring, a selection mark) at least 3:1.

**The hand-off and Limine's backdrop:** after Limine's mode set the screen is black (`000000`); the splash starts from it and cuts to its first frame ([plans/1.2.md](../plans/1.2.md), section D3, reworded in stage 8). Limine's `backdrop: 0B1220` (behind a shown menu) and the 1.1 boot-menu wallpaper keep their colours.

**The Dark palette v2 (v0.3):** the concept's values replace the 1.2 tokens:
- `text` `#E6EDF3`, `text.muted` `#9AA9C0`, `text.muted2` `#8B9BB4`;
- `accent` `#1E90FF`, `accent.2` `#22D3EE`, `text.selected` `#5CB8FF`, `text.on.accent` `#04121F`;
- `surface.window` `#111B2E`, `surface.side` (sidebar and fields) `#0D1626`, `border` `#22304A`;
- `switch.off` `#5B6B84`, `disabled` `#5B6B84`;
- the wallpaper stops `#16406E` / `#0F2A4A` / `#0B1220`;
- the app tiles' colours, each with a 1 dp rgba(255,255,255,0.32) edge.

Every text pair is at least 4.5:1 and every control at least 3:1; disabled controls are exempt (section 12; the pairs are in plans/1.6.md C7.3).

**Depth (v0.3):**
- **Opaque:** dialogs and menus' content areas. (A window dragged by its title bar or header stays translucent since 1.6a R4, the owner's decision Q7; R3 drew it opaque.)
- **Windows at rest (1.6a R3, decision Q1):** a window's own background pixels (`surface.window`, `surface.side`) are blended with the **wallpaper alone** (the cached wallpaper with its faint logo, never the icons or windows under it) at 0.72 (184/256), inside the window's rounded shape; text, icons, selections and edges stay opaque. Every pair passes against the wallpaper's brightest pixel (section 12). The strengths are the owner's choice after R4; windows stay translucent while dragged (1.6a R4, the owner's decision Q7).
- **Translucent:** the taskbar and the M panel (the widgets' cards and Quick settings when they come, R7 and R8) blend their own background over the frosted copy of the wallpaper at the one glass strength: Subtle 0.86, **Medium 0.72 (the default)**, Strong 0.625 (1.6a R4, R-11). The Transparency switch off makes them opaque (R5). A text on them is checked over the frosted copy's brightest and darkest colours.
- **Shadows:** soft, downwards, from one integer profile as 9-slices:
  - windows `0 16 40` at 0.40;
  - the taskbar `0 10 28` at 0.40;
  - panels and menus `0 12 32` at 0.40;
  - cards `0 8 24` at 0.25;
  - Light mode 0.14-0.18.
  No other glow.

## 3. Fonts

- **The interface font is Inter** (SIL OFL 1.1, v0.3; pinned by version and SHA-256 in `THIRD_PARTY_ASSETS.md`), drawn from 4-bit grey glyphs made at build time:
  - faces: 11/600 (section headings, capitals, +0.4 dp tracking), 12/400 and 12/500 (labels), 13/400 and 13/500 (body), 13/600 (titles), 44/300 (the clock's digits); one set per scale step;
  - weights 300-600 only.
- **Terminus** (SIL OFL 1.1, decision 8 of 1.2) stays the console font (the Console window, the full-screen console, the splash text, the crash screen) and the fallback when the font module is missing. Regular and bold, one size per scale step: **8×16** at 100 %, **10×20** at 125 %, **12×24** at 150 %, **16×32** at 200 %. Bold for window titles, the menu header and the primary button when the font module is missing (Inter 13/600 since R2). The converted font is never called "Terminus Font" in the interface; its licence and copyright travel with Madire (`THIRD_PARTY_ASSETS.md`). It holds code page 437 only, so symbols outside it (the Calculator's × and the like) are stroke icons (section 5).
- **The wordmark "MADIRE OS" and the tagline** use Madire's own capsule letterforms (1.1), drawn as strokes at any size, widely spaced (tracking about 0.4 em for the wordmark, about 0.6 em for the tagline), as in the mockup. The M menu's header uses the same wordmark letterforms at a 10 dp cap height. **One exception (1.3 stage 4a, the owner):** the About window's footer, the tagline, is in the console font (regular), its middle dots code page 437's `0xFA` (section 8).
- **Done in v0.3:** Inter through `stb_truetype` at build time only; the kernel only blends ready glyphs.
- **As built in 1.6a R2 (the owner's GO, 19 Dec 2026):**
  - the glyphs live in the boot module `madire-ui.font` (format in `kernel/display/ui_font_aa.h`), which Limine loads and the kernel reads in place; every face at 100, 125, 150 and 200 %, with the coverage curve x1.35 applied at build time so that 12-13 px text keeps solid strokes (a static check: at least 25 % of the ink at full coverage);
  - the interface's regular and bold are Inter 13/400 and 13/600 at the screen's scale; the other faces are in the module for later stages;
  - text is measured, not counted in cells: pens in 1/64 px, kerning for ASCII pairs only, cuts with "..." by width, a click placed at the nearest letter boundary; the taskbar clock is right-aligned in its box;
  - bytes 0x80-0xFF are code page 437's glyphs (UTF-8 waits for the translations: [backlog.md](../backlog.md), section 8.9);
  - monospace stays the bitmap font: the Console window, the Text Viewer's body and the About window's footer;
  - without the module, or with a module refused, the interface draws in the bitmap font exactly as before R2, with one `uifont:` log line saying why.

## 4. Spacing and shapes

- **Grid:** 4 dp. **Spacing tokens:** 4, 8, 12, 16, 24, 32, 48 dp.
  **Consistent spacing (v0.3):** every gap, padding and offset is a spacing token, or a size named in this guide.
- **Taskbar (v0.3):**
  - floating, centred, 58 dp high, 14 dp from the screen edge, as wide as its content;
  - the M button 44 dp, pinned tiles 34 dp, the App grid button, the status button, a two-line clock;
  - the top bar layout: a 32 dp bar, full width, plus the dock;
  - left or right: 58 dp wide.
- **Menu panel:** 288 dp wide; rows 36 dp high with 16 dp side padding; a 12 dp gap between the icon and the label; dividers 1 dp in `border`.
- **Windows:** a 32 dp title bar (the icon, the title, then minimise, maximise and close at the right, 40×32 dp targets with 12 dp stroke icons), or **the 48 dp integrated header** on Files and Settings (section 8); 16–24 dp inner padding; a 1 dp edge.
- **Corners (v0.3): rounded everywhere, anti-aliased by coverage.** Radius tokens:
  - 20 dp: App grid tiles;
  - 18 dp: the M panel and Quick settings;
  - 16 dp: the taskbar and cards;
  - 14 dp: windows and dialogs;
  - 12 dp: the M button and Quick settings tiles;
  - 10 dp: the desktop icon plate and the status button;
  - 9 dp: taskbar tiles;
  - 8 dp: buttons, fields and the path bar;
  - 7 dp: list and sidebar rows;
  - 6 dp: segments and tooltips;
  - switches and dots fully round.

  Only the top bar is square.
- **Targets:** at least 24 dp, 32 dp preferred.

## 5. Icons

- **Madire's own icons only.** Fluent UI System Icons are inspiration only and Papirus is study only; neither is ever shipped ([references.md](../references.md)).
- **Drawn on a 24 dp grid with 2 dp strokes and round caps,** stored as stroke lists (as `kernel/logo.c` stores the M) and drawn by coverage at every scale; sizes 16, 24, 32 and 48 dp.
- **Colours:** `text` for line icons, `accent` for the active state (and for the Files window's sidebar places, 1.5 stage 12); no multicolour stroke icons. **Colour icons (1.5 stage 12, docs/plans/1.5.md note (12)(a)):** the files and folders are Madire's own full-colour icons (below), drawn from data tables of filled shapes and 2 dp strokes in existing tokens only, never bitmaps; the toolbar's Back, Forward and Up and the Files window's other buttons stay stroke icons. The M in the logo's gradient is the logo, drawn only where it is not a control (the splash, the desktop, the About window); inside a control it is a single-colour icon (section 12: `accent.deep`, the gradient's deep end, is below 3:1 on every surface).
- **1.3 needs:**

| Icon | Drawn as | Where |
|---|---|---|
| M | **`kernel/logo.c` itself (v0.3):** pixel-identical at its native size; at every other size its own geometry and six colours, scaled, with coverage edges, never redrawn or recoloured (one exception: the wallpaper's faint logo mixes evenly between the six colours, in Light since 1.6a S4b and in Dark since S4c; section 19). Sizes: the M button 24 dp, the M panel and top bar 16-24 dp, the About tile 20 dp, About 64 dp, the splash's size, the wallpaper about 60 % of the screen height at 10 % | the M button, the top bar, the M panel, About, the splash, the wallpaper |
| console | a rounded rectangle with `>` and `_` inside | the Console window's title bar, the menus' Console rows |
| about | the letter i in a circle | the About window's title bar, the menus' About rows |
| restart | a circle open at the top right, with an arrowhead | none since 1.5 stage 8 (was the M menu's Restart row and the Restart dialog's title bar; kept) |
| calculator | a rounded rectangle with a display bar and a 2×2 key grid | none in 1.3: drawn and checked since 1.3 stage 2, unused (the Calculator skipped at the 1.3 checkpoint); kept for the later Madire Calculator |
| close | × (two strokes) | every window's close button |
| plus, minus, times, divide, backspace | the symbol's strokes | none in 1.3: drawn and checked since 1.3 stage 2, unused (planned for the Calculator's keys, code page 437 having no ×; the Calculator skipped at the 1.3 checkpoint); kept for the later Madire Calculator |
| chevron | › | reserved for submenus; none in 1.3; since 1.6a D2 at the right end of a menu row that opens a child menu |
| minimise | a line (6, 12)–(18, 12) (1.5 stage 8) | the title bar's minimise button |
| maximise | a square (6, 6)–(18, 18) (1.5 stage 8) | the title bar's maximise button |
| restore | a square (5, 9)–(15, 19) and the square behind it, offset up and right (1.5 stage 8) | the title bar's maximise button while the window is maximised |
| power | a circle at (12, 13), radius 8, open at the top (30° to 330°), and a line (12, 3)–(12, 12) (1.5 stage 8) | the M menu's Power... row, the power dialog's title bar |
| back, forward, up | an arrow left, right, up: its shaft (5, 12)–(19, 12) (up: (12, 5)–(12, 19)) and its head (1.5 stage 12) | the Files toolbar's Back, Forward and Up |

**The Files window's stroke icons (1.5 stage 12, the owner's mockup decisions):** a second stroke table (`kernel/display/icons.c`), the same grid, strokes and caps: new folder (a folder with a plus), new file (a page with its fold and a plus), open (an open folder), rename (a pencil), list (three lines with dots), grid (four squares), check (a tick, for the checkbox), and the sidebar's places: home (a roof, walls and a door; also the path bar's home icon), desktop (a monitor on a stand), documents (a page with two lines), downloads (an arrow onto a line), pictures (a frame with hills and a sun), music (two notes), videos (a play triangle), trash (a lid, a handle, a bin and two slots), This PC (a laptop). Sixteen icons; the buttons' in `text` (`text.muted` greyed), the places' in `accent` (`text.muted` for the places of later stages), the tick in `text.on.accent` on the checkbox's `accent`.

**The Pin rows' icons (1.5 stage 15f, the owner's decision of 2026-12-07):** two more stroke icons in the second table, the same grid, strokes and caps, Madire's own drawing:

| Icon | Drawn as | Where |
|---|---|---|
| pin | an upright push pin: its head (6, 3)–(18, 3); its body (8, 3), (8, 10), (4, 15), (20, 15), (16, 10), (16, 3), flaring out at the bottom; its needle (12, 15)–(12, 21) | the menus' Pin to M panel and Pin to taskbar rows (16 dp, the row's `text`, `text.muted` greyed) |
| search | a magnifier: a circle at (10.5, 10.5), radius 6.5, and its handle (15.5, 15.5)–(20, 20) (1.6a R4-3) | the M panel's and the App grid's search fields |
| apps | nine dots at x and y 6, 12 and 18 (1.6a R4-3) | the taskbar's App grid button |
| unpin | the pin's three strokes crossed out by a slash (3, 3)–(21, 21) | the menus' Unpin from M panel and Unpin from taskbar rows; a Pin row showing its alternative Unpin shows this icon too (the flip changes the icon and the label together) |

The menus' sizes do not change: every row already has the 16 dp icon place at 16 dp from the menu's left, empty on the rows with no icon.

**The colour icons (1.5 stage 12):** two designs each, on a 16 dp grid and a 48 dp grid (a box of at most 40 pixels uses the 16 dp design); filled rounded rectangles and polygons (4 × 4 samples a pixel) and 2 dp strokes, each in one token (`kernel/display/ui_cicon.h`, `cicons.c`):

| Icon | Drawn as |
|---|---|
| folder | the back in `accent.hover` (the S12 change: `accent.pressed` was 2.92:1 on `surface.active`) with a tab at the right end, its left side at the M's stroke angle; the front in `accent` with a 1 dp `accent.light` line along its top |
| Home, Desktop, Documents, Downloads, Pictures, Music, Videos | the folder with an emblem in `text.on.accent` on the front (48 dp: 2 dp strokes: a house, a monitor, a page with lines, an arrow onto a line, a frame with a hill and a sun, a note, a play triangle; 16 dp: filled shapes) |
| file | a `text` page with a `text.muted` folded corner |
| text file | the file with three `accent` lines |
| link | the file with the link badge: a `surface` disc with a `text` arrow at the bottom left |
| Trash, empty / full | a tapered `text.muted` bin with three `bg.deep` slots and a `text` lid (empty: with its handle; full: an `accent.light` and a `warning` sheet above the lid) |

Nothing resembles another system's icons; Papirus is study only, Fluent UI System Icons inspiration only. Each icon's outline is at least 3:1 against every surface it is drawn on and each emblem at least 3:1 against its fill (section 12).

## 6. Layout and display scaling

- **Every size is in dp** (density-independent pixels) and every element is anchored (left, right, top, bottom or centre) to the screen or to its parent; nothing is placed for one screen size.
- **Scale `s`** in quarter steps, 4, 5, 6 or 8 (100, 125, 150 or 200 %), chosen from the screen height `H`: `H < 900` → 4; `H < 1080` → 5; `H < 1440` → 6; otherwise 8.
- **Pixels from dp:** `px = (dp × s + 2) / 4`, integers only (round half up).
- **Bitmaps** scale nearest-neighbour: `x_src = x_dst × w_src / w_dst`. **Anti-aliasing** by coverage in 24.8 fixed point with an integer square root. **No floating point** anywhere: the kernel is built without SSE.
- **Smallest supported screen:** 800×600 (decision 2 of 1.2: any mode from 800×600 at 32 or 24 bpp).
- **The desktop's composition (v0.3):**
  - the Glow wallpaper (section 2) with the logo at 10 %, right of centre;
  - the desktop icons in a column (left 20, top 22, 92 dp wide, 10 dp apart); **as built in 1.6a R3:** cells 92 × 82 dp, the icon in its flat tint with its 1 dp `bg.deep` edge, the name below it in the 12/500 face, `text` with a 1 dp shadow (black at 0.50, one dp down) and no plate; a selected icon on a plate (radius 10 dp, `accent` at 0.28) with a 1 dp `accent.2` edge at 0.75 (the owner's decision; 0.60 was 2.68:1 at worst) and a soft shadow; a cut icon dimmed to 0.70 (its name not); the names are checked against the rendered wallpaper (section 12); **three sizes since 1.6a D2 (the owner's Q3, 31 Dec 2026):** Large 55 dp in cells of 115 × 102 dp, Medium 44 dp in 92 × 82 dp (as before), Small 35 dp in 74 × 66 dp (at 100 % the icon's simpler drawing for small sizes); names in the 12/500 face at every size, 10 dp between cells; with Align icons to grid off an icon may lie anywhere above the taskbar, never over another;
  - the widgets at the right (224 dp wide, 16 dp from the edge; not at 800x600);
  - the floating taskbar.

  The splash fades into the desktop over 300 ms (a cut with reduced motion). Windows open centred in the work area above the taskbar, each later window 24 dp lower and further right than the one below it when that place is taken, and never under the taskbar. **A dragged window (1.3 stage 4a, the owner)** moves 1:1 with the pointer, then is clamped: never under the taskbar (its bottom at most the taskbar's top), its title bar always on the screen (its top at least 0), and at least 48 dp of it on the screen at the left and the right.
- **No hint line (1.3 stage 3b, replacing decision 7's hint):** the desktop shows no "Press any key to open the console" line. Until 1.5 any key opened the Console window; since 1.6a S2 Ctrl+Alt+T does, and a letter or digit selects an icon ([shortcuts.md](../shortcuts.md)).

## 7. Tagline

**"SIMPLE · SECURE · FURTHER TOGETHER"** (decision 15 of 1.2), in small capitals with the middle dot `·` between the words, in `text.muted`, below the wordmark. The mockup's taglines are not used.

## 8. Windows (v0.2)

**As built in 1.6a R3 (v0.3; these rules replace the ones below where they differ):** 14 dp corners, anti-aliased, with the window shadow (section 2) on every window and dialog; at rest a window's background is translucent over the wallpaper (section 2, Depth). The title bar stays 32 dp; minimise, maximise and close are 40 × 32 dp targets with 12 dp icons, at the right end; the close icon on hover and while pressed is `text.on.danger` (white) on `danger` and `danger.pressed` (`text` was 2.95:1 on `danger`). **The integrated header (Files):** no title bar; a 48 dp header holds the window's own controls (section 14) with the three window buttons at its right end, 8 dp down; the window moves by the header's free part (its grip), which also maximises on a double click and opens the window menu on a right click. Dialogs take the same frame (14 dp corners, the shadow) and stay opaque.

- **The frame:** the title bar and the body both in `surface.window` (no line between them, as in the mockup); a 1 dp edge all round, `border.window` on the active window and `border.inactive` on the others; 6 dp corners.
- **The title bar (32 dp):** the window's icon (16 dp) 8 dp from the left edge, centred vertically; the title 8 dp after it, in bold, `text` on the active window and `text.muted` on the others; at the right end the close button, a 32×32 dp target. No minimise or maximise button in 1.3 (decision 10). **1.5 stage 8 (C4):** left of the close button, the maximise button (the restore icon while maximised) and then the minimise button, each a 32×32 dp target with its 16 dp icon in `text`; no fill when normal, `surface.hover` on hover (shown by the pointer, as Cancel's), `accent.pressed` while pressed (*chosen*), square corners; the title is clipped 8 dp before the leftmost button. The Console window has minimise only (its 80×25 grid stays); the About window both; a dialog neither. **Minimise** hides the window to its taskbar button (the focus passes to the top window not minimised); **maximise** fills the area above the taskbar, and restore puts back the rectangle it had; a maximised window is not dragged, and a window whose content has its own size (the About window) shows it centred across, from the top; a **double click** on the title bar (the second press within 500 ms of the first click, within 4 dp) toggles maximise.
- **Resizing (1.5 stage 9, C4):** a resizable window (the About window in 1.5; the Console window and dialogs are not) has a grab band 8 dp wide inside each edge (8 px at 100 %, 10 at 125 %, 12 at 150 %, 16 at 200 %); where two bands meet, a corner moves both edges. The title-bar buttons come first, so the top-right corner is the close button. Dragging the band moves those edges with the pointer; the others stay. A window is never smaller than its own size (the About window only grows; its content stays its own size, centred across, from the top, as when maximised) nor larger than the area above the taskbar; an edge never goes further off the screen than it was, and 48 dp stay on the screen. No band on a maximised or minimised window. The pointer keeps its one shape (no resize pointer in 1.5). A window opens again at its own size (sizes are not saved).
- **Snapping (1.5 stage 9b, C4):** a title-bar drag that ends with the pointer within 4 dp of the screen's top edge (above the taskbar) maximises a window that can maximise; within 4 dp of the left or right edge it fills that half (the screen's left or right half above the taskbar) if the window is resizable and its own size fits the half. The rectangle the window had when the drag began comes back when it is restored. Pressing the title bar of a maximised or snapped window and moving more than 4 dp drags it away: it takes its own size again under the pointer and the drag goes on. A snapped window has no grab band. No preview is drawn while dragging.
- **The close button:** the close icon (16 dp) in `text`, centred in its target. **Hover:** the target filled with `danger`, the icon in `text`. **Pressed:** filled with `danger.pressed`. The fill covers the whole 32×32 dp target; at the window's top right corner it follows the 6 dp corner. *Chosen, not sampled* (the mockup is static).
- **Focus:** the active window is the one last clicked or opened; only it receives keys. The edge and the title's colour are the only marks of focus. A click on the empty desktop leaves no window focused (all inactive; keys then act on the desktop's icons, since 1.6a S2); closing the focused window passes the focus to the top window left (1.3 stage 4a, the owner).
- **The Console window:** its client area is exactly the 80×25 grid at the screen's scale (640×400 at 100 %, 800×500 at 125 %, 960×600 at 150 %, 1280×800 at 200 %), with no padding; the title "Console".
- **The Console window's bottom corners (1.3 stage 4b, the owner):** the grid is clipped to the window's inner rounded shape (the window shrunk by its 1 dp edge, radius 6 dp less the edge), so the edge stays whole at the rounded corners.
- **The About window:** 352 dp wide; 24 dp padding; the M (64 dp), 16 dp, the wordmark (cap height 16 dp), 24 dp, a two-column list in the console's font (labels in `text.muted`, values in `text`, 12 dp between rows, the values' column 112 dp from the labels'): Version, Boot loader, Display, Memory, Mode (the value "Live (memory only)"); a 1 dp divider in `border` with 16 dp above and below; the tagline as the footer. No value that changes on its own (no uptime), so the window's pixels are fixed for a given boot. When it has the focus, Esc closes it (the keyboard's way to close it, also on a boot without a mouse). **Its details (1.3 stage 4a, the owner's answers):** the title "About Madire OS" with the about icon; 377 dp high (the 32 dp title bar, 24 dp, the M 64, 16, the wordmark 16, 24, five rows of 16 with 12 between, 16, the divider 1, 16, the footer 16, 24); the M, the wordmark (the splash's stroke weights and tracking at its cap height) and the footer (in the console font, `text.muted`) centred, the list at the 24 dp padding; the values: Version (the kernel's), Boot loader (the loader's own name, "-" if it gives none), Display (`WxHxD`), Memory (the usable MB, "127 MB"), Mode. **A value that does not fit its column** (the 24 dp right padding is never crossed) is cut and ends with "..." (three ASCII dots); the full value is logged.
- **The Calculator window (if it goes ahead, decision 15). Deferred at the 1.3 checkpoint: not in 1.3.** Kept as a starting point for the later Madire Calculator (a user-space app with Standard, Scientific and Financial modes), whose layout is decided in its own plan. The key styles (`ui_style_key`, `ui_style_key_equals`) exist and are checked in the toolkit's scenes since 1.3 stage 2. The layout as planned: 252 dp wide (16 + 4 × 52 + 3 × 4 + 16); 16 dp padding; the display line 48 dp high, right-aligned, bold, in `text` on `surface`, 4 dp corners; then a 4×5 grid of keys, each 52×40 dp with 4 dp gaps: C, ±, %, ÷ / 7, 8, 9, × / 4, 5, 6, − / 1, 2, 3, + / 0, ., ⌫, =. Keys in `surface.active` with `text` labels; the `=` key in `accent` with `text.on.accent`; a pressed key filled with `accent`, its label or icon in `text.on.accent` (section 12: `border` on `surface.active` would be 1.08:1, too faint for a state); the operators and ⌫ are stroke icons.

## 9. Menus and dialogs (v0.2)

- **The panel:** `surface` with a 1 dp `border.panel` edge and 6 dp corners; rows 36 dp high; the row's icon (16 dp) 16 dp from the left, the label 12 dp after it in `text`; a **hovered or keyboard-selected row** filled with `surface.active` and marked by a 2 dp `accent` bar along its left edge, inset 4 dp from the row's top and bottom (*chosen*: the mockup shows none; the bar is what meets the 3:1 rule, section 12, since `surface.active` on `surface` is only 1.16:1); dividers 1 dp in `border`, 4 dp above and below; 4 dp of padding at the panel's top and bottom. **Details (1.3 stage 5, the owner):** a row spans the panel inside its 1 dp edge; the selected row's fill is clipped to the panel's inner rounded shape (the panel shrunk by its edge, radius 6 dp less the edge), so the edge stays whole at the corners; dividers are inset 16 dp at both ends (the rows' side padding).
- **The M menu:** 288 dp wide; a 48 dp header with the M (24 dp) 16 dp from the left and the wordmark "MADIRE OS" (10 dp cap height) 12 dp after it, a divider under it; then the rows About, Console, a divider, Restart (since 1.5 stage 6: Power..., with the power icon since 1.5 stage 8). It opens with the mouse with no row selected, and with the Super key with its first row (About) selected and marked by the focus ring; the Super key or Esc closes it, Up, Down and Enter work as in every menu. It opens with its left edge 8 dp from the screen's left edge and its bottom 8 dp above the taskbar; the M button's cell is filled with `surface.active`, with a 2 dp `accent` bar along its bottom edge, while the menu is open or the button is pressed (section 10). **Its height (1.3 stage 5, the owner):** 182 dp: 4 dp padding, the 48 dp header, a divider (4 + 1 + 4), the rows About and Console (36 each), a divider (4 + 1 + 4), the row Restart (36), 4 dp padding.
- **The M panel (v0.3, 1.6a R4-3; docs/plans/1.6.md R-7 and R-16; the owner's decisions on R4-3's pre-code report, 26 Dec 2026; it replaces the 640x720 grid of 1.5 stage 15e):** three sizes, Small 480x560 dp (cells 72x76, tiles 40 dp), **Medium 560x672 (cells 84x84, tiles 44 dp; the default)** and Large 640x680 (cells 96x88, tiles 48 dp), each no taller than fits above the taskbar less 8 dp above and below; the user's choice comes on R5's Settings > Taskbar page. Centred across the screen (never closer than 8 dp to a side), 8 dp above the taskbar; radius 18 dp, `surface.window` over the frosted copy at the glass strength (section 2's translucency), a 1 dp `border.panel` edge; no header row. **Its first style, Grid**, stacks its parts down the panel from a style table (a later style or option adds table rows, not new drawing code): the search field (80 dp: the field 40 dp tall from 24 dp, its width the panel's less 24 dp each side), the heading row (40 dp: "Pinned", or "Apps" while searching, on the left; "All apps" with a chevron on the right, 32 dp tall, which opens the App grid), the grid (what the other parts leave), the page dots (40 dp) and the footer (64 dp: a divider along its top, the avatar and "user" on the left, Power... on the right). **The search field:** `surface.side`, radius 8 dp, a 1 dp `text.muted2` edge (2 dp `accent` while it has the keyboard focus, with a 1 dp `text` caret), the search icon (16 dp, `text.muted`) 12 dp in, the query in `text` or the placeholder "Search apps" in `text.muted2` from 40 dp. **Search:** app names only (Files, Console, About), matching at the start of any word, ignoring case; pins never match; while searching the grid shows the matches in order, or "No apps match" in `text.muted`. Typing a letter with the panel open starts a search; Up from the grid's first row reaches the field; Tab moves through the field, the grid, All apps and Power... (Shift+Tab back). What is highlighted is what Enter opens, and typing wins (the owner's rule on R4-3's review, 27 Dec 2026): each letter typed highlights the first match (as the keyboard does, with the ring), a pointer resting over an item changes nothing, and only a pointer move onto an item highlights it; Enter with a query that matches nothing opens nothing; Esc clears the query, then closes the panel. With search unable to work (no memory for it), the field is not drawn and one `desktop:` log line says why. **The tiles:** each cell's tile centred from 6 dp (radius 12 dp, drawn as the taskbar's: the app's colour, its white silhouette, the 1 dp white edge at 0.40), its label (12/400, `text`, cut with "...") 6 dp below; the selected cell's plate in `surface.active` (inset 2 dp, radius 8 dp) with the focus ring (2 dp `accent`, radius 10 dp).
- **The App grid (v0.3, 1.6a R4-3; docs/plans/1.6.md R-7):** a full-screen layer under the floating taskbar (the taskbar stays on top), opened by the taskbar's App grid button or the M panel's "All apps". Its backdrop is the frosted copy mixed toward `bg.deep` at 0.55 (windows hidden behind it). The search field (360x40 dp, 48 dp from the top, centred; drawn as the M panel's) while search works; the grid from 120 dp, cells 128x124 dp, as many columns as fit 64 dp from each side (5 at 800 wide, at most 6) and rows above the taskbar (3 at 600 high, at most 4), centred across the screen; each cell a 76 dp tile (radius 20 dp, the app's colour, its white silhouette at 60 % of the tile, the 1 dp white edge at 0.40) 8 dp from the cell's top and its label (13/400, `text`) 8 dp below; the selected cell's plate `surface.active` (inset 4 dp, radius 12 dp) and its focus ring (2 dp `accent`, inset 2 dp, radius 14 dp). Page dots, only with more than one page: 8 dp dots in 16 dp cells under the grid, the page shown in `accent`, the others `text.muted`; a click on a dot or the mouse wheel turns the page. Search, Enter and Esc as the M panel's; Tab moves between the field and the grid, PgUp and PgDn turn the page; a click outside every tile, Esc with no query, the App grid button again or opening an app closes it.
- **The right-click menu (desktop):** 224 dp wide, no header; the rows "Open Console" and "About Madire OS". It opens with its top-left corner at the pointer's hot spot, moved left or up as needed to stay on the screen and above the taskbar. It opens when the right button is pressed (1.3 stage 5, the owner), with no row selected; 80 dp high (4 dp padding, two rows, 4 dp padding). **As built in 1.6a D2 (docs/plans/1.6.md R-18):** 264 dp wide; the rows View ›, Sort by ›, Refresh; Paste; New ›, Open Console, About Madire OS (a divider after Refresh and after Paste; the Undo and Redo rows on top when there is something to undo or redo); 278 dp high, 323 with one of those two rows, 359 with both.
- **Child menus (1.6a D2; the toolkit's, for Settings too):** a row that opens one has the chevron (section 6) at its right end and no shortcut. The child is a panel of the same style, 264 dp wide, its first row level with the row that opens it, at the parent's right edge (no gap); at the parent's left edge when it does not fit on the right; moved up as needed to end above the taskbar. It opens after the pointer has rested 200 ms on the row, at once by a click, Right or Enter (then with its first row selected and the ring); one level only, one open at a time; the row that opened it stays selected. Left or Esc closes the child alone, a rest on another row of the parent closes it, choosing a row or a click outside closes both. A row whose child has no usable row is greyed. **One of several** is shown by a dot (8 dp, `accent`) where a tick would be: View's three sizes. *View:* Large icons, Medium icons, Small icons; Auto arrange icons, Align icons to grid (greyed while Auto arrange is on); Show desktop icons (233 dp high). *Sort by:* Name, Size, Item type, Date modified (152 dp). *New:* Folder, File (80 dp).
- **Closing:** a click outside the menu, Esc, or choosing a row closes it; Up and Down move the selection, Enter chooses. **A click outside a menu only closes it (1.3 stage 5, the owner):** the click does nothing else (no window is raised or focused by it).
- **The power dialog (1.5 stages 6 and 8; it replaced the Restart dialog below):** the same window and layout, titled "Power" with the power icon, the text "Shut down or restart Madire OS?" over the mode's second line ("Files in Live mode are lost." in Live mode), and three buttons 96×32 dp at 32, 136 and 240 dp across: **Cancel** and **Restart** in the secondary style, **Shut down** in the primary style (bold), with the Restart dialog's states, focus and keys (Cancel focused first; Tab moves through the three).
- **The confirmation dialog (Restart, decision 9; 1.3–1.4):** a window of the section 8 style, 360 dp wide, titled "Restart", with no close button other than the title bar's; 24 dp padding; the text "Restart Madire OS now? Files in Live mode are lost." in `text`; 24 dp below it, right-aligned with 8 dp between them, two buttons 96×32 dp, 4 dp corners: **Cancel** (secondary: `surface.active`, label `text`) and **Restart** (primary: `accent`, label `text.on.accent`, bold). **Hover:** Cancel `surface.hover`, Restart `accent.hover`, labels unchanged. **Pressed:** both filled with `accent.pressed`, label `text` (`text.on.accent` would be 3.47:1 there). *Chosen, not sampled.* Cancel has the focus when the dialog opens; Enter presses the focused button, Esc and the close button cancel, Tab moves the focus. While the dialog is open it keeps the keys and clicks (other windows don't react). **Its layout (1.3 stage 5, the owner):** 172 dp high (the 32 dp title bar, 24 dp, two text lines, 24 dp, the buttons, 24 dp); the text in two lines in the console's font, "Restart Madire OS now?" at 56 dp and "Files in Live mode are lost." at 76 dp from the dialog's top (39 characters of 8 dp fit its 312 dp); the buttons at 116 dp, Cancel from 136 to 232 dp across and Restart from 240 to 336 dp; centred in the area above the taskbar. A dialog opened by the keyboard (Enter on the Restart row) shows its focus ring at once.
- **The focus ring:** a 2 dp ring in `accent`, 2 dp outside the focused button or key, drawn only after the keyboard has moved the focus (or a menu was opened with the Super key); in a menu the keyboard-selected row's ring lies 2 dp inside the panel's edge. **Its place in a menu (1.3 stage 5, the owner):** a 2 dp `accent` frame of radius 4 dp around the row, from 2 dp after the row's left end (just right of the 2 dp selection bar) to 2 dp before its right end, the row's full height. **On a desktop icon (1.6a R3-2, the owner's decision):** in `text`, 2 dp inside the icon's cell (radius 8 dp), since over the wallpaper and the selection plate `accent` fell to 1.80:1 (section 12).

## 10. The taskbar and its clock (v0.2)

- **The bar:** 40 dp, full width, `surface.bar`, with a 1 dp `surface.bar.edge` line along its top; square corners.
- **The M button:** the 40×40 dp cell at the left end; the M (24 dp) centred in it, in `accent` (section 5); the cell filled with `surface.active` on hover, while pressed and while the M menu is open, with a 2 dp `accent` bar along the cell's bottom edge while pressed or open (*chosen*: the mockup shows only the open state; the bar meets the 3:1 rule, since `surface.active` on `surface.bar` is only 1.23:1). **Details (1.3 stage 5, the owner):** the fill starts below the taskbar's 1 dp top line (the line stays whole); a click on the M button toggles the M menu when the button is released over it (pressed: the pressed state; released elsewhere: nothing).
- **The clock (decision 11):** 24-hour `HH:MM` (two digits each, leading zeros, a colon), in the console's font, in `text`, centred vertically, its right edge 16 dp from the screen's right edge. Read from the CMOS real-time clock, updated when the minute changes; no date and no time-zone label (QEMU's clock is UTC, VirtualBox's the host's local time). An unreadable clock shows `--:--`.
- **Nothing else in 1.3:** no pinned apps, no window buttons, no tray.
- **The window buttons (1.5 stage 8, C4):** one per open window (minimised ones included), in the order the windows opened, from 4 dp after the M button's cell to at most 16 dp before the clock, 4 dp apart, each 160 dp wide or less (the space shared evenly, never under 40 dp), from below the bar's top line to its bottom; the window's icon (16 dp) 8 dp from the button's left and its title in the console's font at 32 dp, both in `text`, centred vertically, the title clipped 8 dp before the button's right. States as the M button's: hover fills `surface.active`; the focused window's button and a pressed one also carry a 2 dp `accent` bar along the bottom; a minimised window's button looks normal. A click (released over it) restores a minimised window, minimises the focused one, or raises and focuses any other; a middle click closes the window (the Console window hides, as with its close button).
- **Alt+Tab (1.5 stage 8, the owner's request):** no overlay: the taskbar is the switcher. While Alt is held, each Tab moves a 2 dp `accent` ring of radius 4 dp, 2 dp inside a window button, through the windows in the order they were last focused (minimised ones included; the first Tab marks the previous window); Shift+Alt+Tab moves back; releasing Alt restores, raises and focuses the marked window; Esc (Alt still held) cancels. Not while a menu or the dialog is open; plain Tab still reaches the focused Console window.
- **The Super key and the window shortcuts (1.5 stage 9b, docs/plans/1.5.md item (6)):** the Super key (shown as "M") opens the M menu when it is released, and only if no other key and no mouse button was pressed while it was held (holding it does not repeat). With it held: Up maximises the focused window; Down restores a maximised or snapped window, else minimises it; Left and Right fill that half (on the other half: restored); D shows the desktop (all windows minimised) and pressed again brings them back as they were, unless a window was opened, closed, restored, minimised, maximised or snapped in between; M minimises all windows and Shift+M restores what M minimised; Pause opens About. Alt+F4 closes the focused window (the Console window hides); it does nothing with no window focused, while Alt+Tab is switching, or while a menu or the dialog is open. With a menu open, a Super shortcut closes it first; with the dialog open, the Super key and its shortcuts do nothing.
- **The floating taskbar (v0.3, 1.6a R4-2c; docs/plans/1.6.md, R-12 and R-13; it replaces the 40 dp bar, the window buttons and the one-line clock above):** a bar 58 dp high, 14 dp above the screen's bottom, as wide as its items (centred, never closer than 14 dp to a side), radius 16 dp, `surface.bar` over the frosted copy at the glass strength (section 19's translucency; with no copy, over what lies below at 0.88), its 1 dp `surface.bar.edge` line and the taskbar's shadow. The work area for windows is the screen above its top band (`H - 72 dp`). Inside, from the left (8 dp in): the M (a 44 dp cell, radius 12, its 1 dp white edge at 0.40), a 1x26 dp `border` separator, then the tiles, 8 dp apart, then the clock 12 dp after the last tile and 12 dp from the bar's right end. **Tiles:** 34 dp, radius 9, filled in the app's colour (Files `#1E6FD9`, Console `#334155`, About `#0F2A4A`; any other pin or window slate `#334155`), mixed 0.12 toward black while pressed (the owner's decision of 26 Dec 2026: toward white put a slate pin's folder and Trash tints under 3:1), a 1 dp white edge at 0.40 inside the shape, the icon at 60 % of the tile in white (on an app's tile a colour icon as its white silhouette; on a slate pin a colour icon keeps its tints); a window's tile has a 5 dp `#22D3EE` dot 4 dp below it (half strength while minimised); the focus and Alt+Tab ring 2 dp outside the tile. Files and Console are fixed (always first; their Unpin greyed), the user's pins follow (at most 9), then the open windows that have no pin. **Magnify:** the tile under the pointer grows to the Magnify step (Small 1.25, Medium 1.5 by default, Large 1.8), its neighbours less, eased over 14 ticks, the hot tile staying at its rest centre (the bar widens both ways); its name plate (radius 6) shows at once, centred over it, its bottom 8 dp above the grown tile; while a menu, a dialog or a drag is open, nothing grows. **The clock:** two lines, right-aligned, the time `HH:MM` in the bold face in `text` and below it the date (`26 Dec`) in the small face in `text.muted` (on a boot without the font module, in the time's face). **Contrast** (the unit suite `test_ui_contrast`, over the real frosted Glow at each strength, the worse of the brightest and darkest pixel): time 15.01-15.58, date 7.44-7.72, tile edges 4.15-7.51 (Medium 4.23-7.36), the dot 9.82-10.18 and 3.37-3.40 at half strength, the M's edge 3.75-3.78 at rest and 4.16-4.32 open (N).
- **The App grid button (v0.3, 1.6a R4-3; the owner's Q2, 26 Dec 2026):** the dock's last item, 8 dp after the last tile, a 34 dp square that never magnifies; the apps icon (nine dots, 3x3, 20 dp; section 5) in `text`. Hovered: filled with `surface.active` (radius 10 dp); pressed and while the App grid is open, also a 2 dp `accent` line 12 dp wide, 3 dp above the button's bottom. A click (released over it) opens the App grid, or closes it when it is open. It widens the centred bar by 42 dp, so the M and every tile sit 21 dp further left than in R4-2c, and the clock 21 dp further right.

## 11. The pointer (v0.2)

- The 1.2 pointer (a 12×18 dp arrow, white with a dark outline, `kernel/display/pointer_core.c`) is the only pointer shape in 1.3; on the desktop it is always drawn, from the first mouse packet on (decision 8). No other shapes (no move or text cursors) in 1.3.
- **1.5 stage 14b: the v1.5 pointer set** (docs/plans/1.5.md, notes (11), (12)(b), (14), (15)). Madire's own drawings on a 1 dp grid, a 1 dp `bg.deep` edge around `text` strokes, scaled as the arrow (which is unchanged, pixel for pixel); each with its hot spot (the point that acts): resize east-west 16×9 dp (hot spot 8, 4), north-south 9×16 (4, 8), the two diagonals 13×13 (6, 6); move 17×17 (8, 8); the I-beam 7×18 (3, 9); the hand 14×18 (5, 0), an `accent` cuff line; busy, the arrow with a ring of eight dots, the leading dot in `accent`, 22×22 (0, 0), 8 frames of 125 ms turned by the timer, never blocking input; the drag pointers, the arrow with a page (drag move), with an `accent` disc and a `bg.deep` plus (drag copy), with a `danger` circle and slash (not allowed), 22×22 (0, 0). **When each shows**, in this order: a Files drag (wherever the pointer is); a window dragged by its title bar (move); a resize (its edges' pointer); a menu or dialog open (the arrow); over a window's grab band (its edges' pointer: left or right east-west, top or bottom north-south, top left or bottom right the falling diagonal, top right or bottom left the rising one); over the Files window: busy while an action runs or a folder has been read for 200 ms or more (over the Text Viewer while its file has), the I-beam over the rename field, the hand over a path-bar part; over the desktop, the I-beam over a desktop icon's rename field (1.5 stage 15b); otherwise the arrow. At Shut down and Restart the busy pointer is drawn once (not turned: the desktop's loop does not run again).

## 12. Contrast (v0.2)

Every text and icon colour against each background it appears on. Ratios are WCAG 2.x contrast ratios (relative luminance from the sRGB channels), computed on 2026-10-24 from the adopted token values with a standard-library script outside the repository, rounded to two decimals; **recomputed for v0.3 on 2026-12-25 (1.6a R3)** from `kernel/display/tokens.h`, with the rows of the new tokens added (a row's "1.x to 1.6a R2" names a use that R3 ended; the row stays for the record). **Rules:** **T** text, at least 4.5:1; **L** large text (at least 18 dp, or 14 dp bold), at least 3:1; **N** icons and non-text interface parts (a control's identifying graphic, a focus ring, a selection or state mark), at least 3:1. The stage 4 checks (and every later stage that draws one of these pairs) follow this table; a pair not in it is added here, with its ratio, before it is drawn. **The Calculator rows (1.3 checkpoint):** the Calculator is skipped in 1.3; the rows below that name its display, keys, operator icons or focus ring keep their ratios, since the key styles are drawn in the toolkit's scenes (1.3 stage 2) and checked; no Calculator window is drawn in 1.3.

**Text**

| Foreground | Background | Where | Ratio | Rule | Result |
|---|---|---|---|---|---|
| `text` | `surface.window` | window titles (active), About values, dialog text; list names and grid labels (1.5 stage 10) | 14.57:1 | T | pass |
| `text` | `surface` | menu labels, the M menu's wordmark, the Calculator's display; a text field's text (1.5 stage 10) | 15.07:1 | T | pass |
| `text` | `surface.bar` | the clock (its time since 1.6a R4-2c) | 15.94:1 | T | pass |
| `text.muted` | `surface.bar` | the clock's date, its second line (1.6a R4-2c; over the frosted copy: `test_ui_contrast`) | 7.90:1 | T | pass |
| `text` | `surface.active` | a selected menu row's label, the Cancel button, Calculator key labels (a selected list row and grid cell: `cell.sel` since 1.6a R3) | 13.00:1 | T | pass |
| `text.muted` | `surface.window` | inactive window titles, About labels, the About footer (the tagline); the list's column titles and its Size, Type and Modified texts (1.5 stage 10) | 7.22:1 | T | pass |
| `text.muted` | `surface.active` | a selected menu row's key hint (the list's selected row: `cell.sel` since 1.6a R3) | 6.44:1 | T | pass |
| `text.muted` | `surface` | a menu row's key hint and a greyed menu row's label (1.5 stage 13; reserved until then) | 7.47:1 | T | pass |
| `text.on.accent` | `accent` | the Restart button's label, the `=` key, a pressed Calculator key | 5.84:1 | T | pass |
| `text` | `bg.deep` / `bg.low` / `bg.base` | the splash's wordmark on the wallpaper (its darkest to brightest flat areas; the desktop has no text on the wallpaper since 1.3 stage 3b) | 15.50 / 14.18 / 12.91:1 | L | pass |
| `text.muted` | `bg.deep` / `bg.low` / `bg.base` | the splash's text line and ready line on the wallpaper | 7.68 / 7.03 / 6.40:1 | T | pass |
| `text` | `accent.glow` | the wordmark over a curve's blue core | 2.43:1 | L | **fail: not allowed** |
| `text.muted` | `accent.glow` | the tagline or hint over a curve's core | 1.20:1 | T | **fail: not allowed** |
| `text` | `accent` | (not used: below T) | 2.74:1 | T | not used |
| `text.on.accent` | `accent.hover` | the Restart button's label on hover | 7.80:1 | T | pass |
| `text` | `accent.pressed` | a pressed dialog button's label | 4.52:1 | T | pass |
| `text` | `surface.hover` | the Cancel button's label on hover | 8.90:1 | T | pass |
| `text.on.accent` | `accent.pressed` | (not used: below T) | 3.54:1 | T | not used |
| `danger` | `surface.window` | (1.5 stage 12 to 1.6a R2: the Files window's status line about something that failed; since R3 `danger.text`) | 4.95:1 | T | pass |
| `text` | `bg.deep` | (1.5 stage 15b to 1.6a R2: a desktop icon's name on its `bg.deep` plate; since R3 the name lies on the wallpaper with a shadow: the paragraph below) | 15.50:1 | T | pass |
| `text` | `surface.side` | Files' sidebar: a place's name; the path field's text (1.6a R3) | 15.32:1 | T | pass |
| `text.muted` | `surface.side` | the path field's ` > ` between folders and its `...` (1.6a R3) | 7.60:1 | T | pass |
| `text.muted2` | `surface.window` / `surface.side` | the status line; the sidebar's headings, FAVOURITES and PLACES (1.6a R3) | 6.10 / 6.42:1 | T | pass |
| `text.selected` | `row.sel` | the selected sidebar row's name (1.6a R3) | 6.63:1 | T | pass |
| `text` | `cell.sel` | a selected list row's name, a selected grid cell's label (1.6a R3) | 10.96:1 | T | pass |
| `text.muted` | `cell.sel` | a selected list row's Size, Type and Modified texts (1.6a R3) | 5.43:1 | T | pass |
| `danger.text` | `surface.window` | the Files window's status line: a message about something that failed (1.6a R3) | 5.92:1 | T | pass |
| `text` / `text.muted` / `text.muted2` | the App grid's backdrop (the frosted copy toward `bg.deep` at 0.55) | the App grid's labels / "No apps match" / (none yet) (1.6a R4-3; `test_ui_contrast`, the worse of the copy's darkest and brightest pixel at 1024x768, since S4c over the even logo; 800x600 11.14 / 5.52 / 4.67) | 10.97 / 5.44 / 4.60:1 | T | pass |
| `text.muted2` / `text` | `surface.side` | the search field's placeholder "Search apps" / its query (1.6a R4-3) | 6.42 / 15.32:1 | T | pass |

**Text on the wallpaper:** the wallpaper is not flat, so its rows above give only the flat areas. **The desktop's icon names (1.5 stage 15b to 1.6a R2)** lay on a `bg.deep` plate or on a selected icon's `surface.active` fill, never on the wallpaper itself. **Since 1.6a R3** a name lies on the wallpaper itself, in `text` with a 1 dp shadow (black at 0.50, one dp down), and is checked against the rendered wallpaper under every one of its pixels in five modes (part 10's labels check: at worst 6.26:1, T); a selected icon's name lies on its plate (`accent` at 0.28 over the wallpaper, at worst 4.92:1, T), whose 1 dp `accent.2` edge at 0.75 is checked as a non-text part over the wallpaper (N; at worst 3.16:1); the focus ring on a desktop icon is drawn in `text` (since R3-2, the owner's decision; `accent` fell to 1.80:1 there) and checked on the plate and on the bare wallpaper (N; at worst 4.92:1). **Since 1.6a D2** an icon may lie anywhere above the taskbar (Align icons to grid off), so the same four are also checked against every colour of the wallpaper there, in the same five modes (part static's places check: the name at worst 6.26:1, on its plate 4.92:1, the plate's edge 3.16:1, the ring 4.92:1). **Since 1.6a S4c** the desktop's box-selection band (1 dp, no fill) is drawn in `accent.2` and checked against every colour of the bare wallpaper above the taskbar, in both themes and the same five modes (N; part static's band check: Dark at worst 4.10:1, 4.16:1 at 800x600 and 1024x768; Light 4.78:1); `accent` there was 2.29:1 in Dark and 3.62:1 in Light. The trace scenes of part 8 draw the plate over `bg.deep`: what lies on it is judged there as computed, the same way. With a user-chosen wallpaper these are checked again (backlog, 1.6b). **No text may lie over a curve's core or its glow** (`accent.glow`, `accent.light`, `glow.hot`). From 1.3 stage 3b to 1.6a R2 the wallpaper rows above applied to the splash only (the desktop put no text on the wallpaper); since R3 the desktop's names are the one exception, checked as above. The 1.2 splash's text does not meet these rules over the rendered wallpaper (measured in 1.3 stage 3b: the wordmark about 2.11:1, the ready line about 1.01:1, "Booting Madire OS" 4.32–5.21:1); this is a recorded follow-up, not changed in 1.3. A new text box on the wallpaper is checked against the rendered wallpaper under it before it is drawn; if it fails, the layout is raised before it is changed (the colours are not).

**Icons and non-text parts**

| Foreground | Background | Where | Ratio | Rule | Result |
|---|---|---|---|---|---|
| `text` | `surface.window` | title-bar icons; the scroll bar's thumb on hover or dragged (1.5 stage 10); the This PC and drive icons' bodies in the list and grid | 14.57:1 | N | pass |
| `text.muted` | `surface.window` | a text field's edge, the scroll bar's thumb (1.5 stage 10) | 7.22:1 | N | pass |
| `text` | `surface` | menu row icons; a focused text field's cursor, against the field's fill (1.5 stage 10) | 15.07:1 | N | pass |
| `text` | `surface.active` | a selected row's icon, Calculator operator icons (a selected list row and grid cell: `cell.sel` since 1.6a R3) | 13.00:1 | N | pass |
| `text` | `surface.bar` | the taskbar window buttons' icons (1.5 stage 8) | 15.94:1 | N | pass |
| `text` | `surface.hover` | a minimise or maximise icon on hover (1.5 stage 8) | 8.90:1 | N | pass |
| `text` | `accent.pressed` | a minimise or maximise icon while pressed (1.5 stage 8) | 4.52:1 | N | pass |
| `text` | `danger` | (1.3 to 1.6a R2: the close icon on hover) | 2.95:1 | N | **fail**: so the close icon on hover and while pressed is `text.on.danger` since 1.6a R3 |
| `text` | `danger.pressed` | (1.3 to 1.6a R2: the close icon while pressed; since R3 `text.on.danger`) | 4.36:1 | N | pass |
| `text.on.danger` | `danger` / `danger.pressed` | the close icon on hover and while pressed (1.6a R3) | 3.48 / 5.15:1 | N | pass |
| `text.on.accent` | `accent` | a pressed Calculator key's operator icon | 5.84:1 | N | pass |
| `accent` | `surface.bar` | the M in the M button | 5.82:1 | N | pass |
| `tile.icon` | `tile.files` / `tile.files.pressed` | the white icon on Files' taskbar tile (its folder as a white silhouette), at rest / pressed (1.6a R4-2c; pressed mixes 0.12 toward black, the owner's decision of 26 Dec 2026) | 4.85 / 5.93:1 | N | pass |
| `tile.icon` | `tile.console` / `tile.console.pressed` / `tile.pin` / `tile.pin.pressed` | the white icon on the Console's tile and on a slate tile (a window or a pin with no app colour), at rest / pressed (1.6a R4-2c) | 10.35 / 11.68 / 10.35 / 11.68:1 | N | pass |
| `tile.icon` | `tile.about` / `tile.about.pressed` | the white icon on About's tile, at rest / pressed (1.6a R4-2c) | 14.48 / 15.46:1 | N | pass |
| `tile.icon` | `tile.settings` / `tile.settings.pressed` | the white gear on Settings' tile, at rest / pressed (1.6a S4c-2) | 7.58 / 8.88:1 | N | pass |
| `icon.tint.folder` | `tile.pin` / `tile.pin.pressed` | a pinned folder's icon on its slate tile, at rest / pressed (1.6a R4-2c) | 4.02 / 4.54:1 | N | pass |
| `icon.tint.home` | `tile.pin` / `tile.pin.pressed` | a pinned Home's icon on its slate tile (1.6a R4-2c) | 5.73 / 6.46:1 | N | pass |
| `icon.tint.trash` | `tile.pin` / `tile.pin.pressed` | a pinned Trash's icon on its slate tile (1.6a R4-2c) | 3.67 / 4.14:1 | N | pass |
| `icon.tint.page` | `tile.pin` / `tile.pin.pressed` | a pinned file's page on its slate tile (1.6a R4-2c) | 6.91 / 7.79:1 | N | pass |
| `accent` | `surface.active` | the M in the M button while hovered, pressed or open; the selection bars on a selected row and on the open M button (a selected list row and grid cell: `cell.sel` since 1.6a R3) | 4.75:1 | N | pass |
| `accent` | `surface` | the M in the M menu's header; the menu focus ring; the selection bar beside a row | 5.50:1 | N | pass |
| `accent` | `surface.window` | the focus ring on dialog buttons and Calculator keys; a focused text field's edge, the ring on a focused list row or grid cell (1.5 stage 10) | 5.32:1 | N | pass |
| `danger` | `surface.window` | the close button's hover fill (a state) | 4.95:1 | N | pass |
| `danger.pressed` | `surface.window` | the close button's pressed fill (a state) | 3.34:1 | N | pass |
| `accent` / `text.muted2` | the App grid's backdrop (0.55 toward `bg.deep`) | the App grid's focus ring and the focused field's edge / the field's edge (1.6a R4-3; `test_ui_contrast`, 1024x768, the worse pixel; 800x600 4.07 / 4.67) | 4.01 / 4.60:1 | N | pass |
| white at 0.40 over each tile, at rest / pressed | the App grid's backdrop | the App grid tiles' 1 dp edges: Files 5.29 / 4.84, Console and a slate pin 3.86 / 3.63, About (the lowest) 3.16 / 3.04 (1.6a R4-3; 1024x768; 800x600 About 3.21 / 3.08) | 3.04:1 at worst | N | pass |
| `text.muted2` / `accent` | `surface.side` | the search field's edge / its focused edge, against the field's fill (1.6a R4-3) | 6.42 / 5.59:1 | N | pass |
| `text.muted2` / `accent` | `surface.window` over the frosted copy at Subtle, Medium and Strong | the M panel's search field edge / focused edge, outside the field (1.6a R4-3; 1024x768, the worse pixel) | 5.60 / 4.88, 5.06 / 4.41, 4.67 / 4.07:1 | N | pass |
| white at 0.40 over the field's fill | the App grid's backdrop | (R4-3's pre-code draft of the field's edge, before the owner's Q7) | 2.69:1 | N | **fail**: so the edge is `text.muted2` (4.60:1) |
| `text` | `surface.bar` | the App grid button's icon (1.6a R4-3; over the frosted copy 15.01-15.58, as the clock's time; hovered, pressed or open on `surface.active`: 13.00) | 15.94:1 | N | pass |
| white at 0.40 (102/256) over the bar | the taskbar at alpha 246, 225 and 205 over each Glow stop, and `surface.active` (the pressed cell) | the M button's 1 px edge (1.6a R1, decision Q6; every app tile's edge from R4): the worst case, the pressed cell #112447. **Logo exempt; button edge >= 3:1:** the logo itself, logo.c's six colours at every size, is exempt as a logo and never recoloured; the button carries the edge, which the static contrast check and `tests/unit/test_ui_desktop.c` require | 3.60:1 | N | pass |
| `accent.hover` | `surface.window` | the Restart button's hover fill (a state) | 7.10:1 | N | pass |
| `accent.pressed` | `surface.window` | a dialog button's pressed fill (a state) | 3.22:1 | N | pass |
| `surface.hover` | `surface.window` | the Cancel button's hover fill | 1.64:1 | N | **fail alone**: hover is shown by the pointer over the button (as the M button's hover); no action depends on it |
| `accent.deep` | `surface` / `surface.window` / `surface.bar` / `surface.active` | (the M's gradient deep end) | 1.83 / 1.77 / 1.94 / 1.58:1 | N | **fail**: so the M inside a control is `accent`, not the gradient (section 5) |
| `accent.light` | the same four surfaces | (the gradient's light end) | 13.23 / 12.79 / 14.00 / 11.42:1 | – | for the record |
| `surface.active` | `surface` / `surface.bar` / `surface.window` | the selected-row and M-cell fills alone (a selected list row and grid cell: `cell.sel` since 1.6a R3) | 1.16 / 1.23 / 1.12:1 | N | **fail alone**: a selected row and the pressed or open M button also carry their `accent` bar (sections 9, 10), which passes; the M button's hover is shown by the pointer over it |
| `border` | `surface.active` | (a pressed key one step lighter: the draft) | 1.16:1 | N | **fail**: a pressed key fills with `accent` instead (section 8) |
| `accent.hover` | `surface.window` / `surface` / `surface.active` | (1.5 stage 12 to 1.6a R2: the folder icon's back and tab; since R3 `icon.tint.folder`) | 7.10 / 7.34 / 6.34:1 | N | pass |
| `accent` | `text` | (1.5 stage 12 to 1.6a R2: the text file icon's lines; 1.5 stage 14b to R2: the This PC icon's screen and the disk icon's light) | 2.74:1 | N | **fail** with R3's `accent`: so these are `accent.pressed` since 1.6a R3 (the owner, 25 Dec 2026) |
| `accent.pressed` | `text` | the This PC icon's screen and the disk icon's light, on their `text` bodies (1.6a R3, the owner's decision) | 4.52:1 | N | pass |
| `text.muted` | `surface` / `surface.active` | a greyed button's icon (Forward with no history), the sidebar's places of later stages (the Trash icon's bin until 1.6a R2) | 7.47 / 6.44:1 | N | pass |
| `accent.light` | `surface.window` / `surface` / `surface.active` | the full Trash icon's sheet (1.5 stage 12) | 12.79 / 13.23 / 11.42:1 | N | pass |
| `warning` | `surface.window` / `surface` / `surface.active` | the full Trash icon's sheet (1.5 stage 12) | 8.43 / 8.72 / 7.53:1 | N | pass |
| `accent` | `surface.hover` | a drop target's 1 dp frame; the memory icon's module on a hovered This PC card (1.5 stage 14b) | 3.25:1 | N | pass |
| `text.muted` | `surface.hover` | the This PC icon's stand and the CD icon's disc on a hovered card (1.5 stage 14b; as text, a hovered card's figures and a drop target row's Size, Type and Modified texts stay in `text`) | 4.41:1 | N | pass |
| `warning` | `surface.hover` | the memory icon's contacts on a hovered card (1.5 stage 14b) | 5.15:1 | N | pass |
| `accent.hover` | `surface.hover` | (1.5 stage 14b to 1.6a R2: the folder icon's back and tab on a drop target row) | 4.34:1 | N | pass |
| `bg.deep` | `text` / `accent` / `text.muted` | the disk icon's slot, the memory icon's chips, the CD icon's hole (emblems on their fills, 1.5 stage 14b) | 15.50 / 5.66 / 7.68:1 | N | pass |
| `accent` | `border` | a This PC bar's used part on its track (1.5 stage 14b) | 4.08:1 | N | pass |
| `text.muted` | `border` | a read-only storage area's bar (1.5 stage 14b) | 5.54:1 | N | pass |
| `surface.hover` | `surface` | a sidebar place as a drop target (1.5 stage 14b to 1.6a R2) | 1.69:1 | N | **fail alone**: the drop target is shown by the pointer over it (the drag pointer and the badge at the pointer) and by its 1 dp `accent` frame, which passes (3.25:1 on `surface.hover`) |
| `accent.hover` | `bg.deep` | (1.5 stage 15b to 1.6a R2: the folder icon's back and tab on the desktop, against its 1 dp `bg.deep` edge) | 7.56:1 | N | pass |
| `accent` | `bg.deep` | the memory icon's module where it meets the desktop icon's edge; (1.5 stage 15b to 1.6a S4b: the band (box selection) on the desktop; since S4c in `accent.2`, the row below); (1.5 stage 15b to 1.6a R3-1: the ring on a focused desktop icon; since R3-2 in `text`, the row below) | 5.66:1 | N | pass |
| `text` | `bg.deep` | a desktop icon's outline (the link badge, This PC) against its 1 dp `bg.deep` edge (1.5 stage 15b); the ring on a focused desktop icon (1.6a R3-2, the owner's decision: `accent` fell to 1.80:1 over the wallpaper; in `text` at worst 4.92:1 on the plate, 6.26:1 bare, part 10's labels check) | 15.50:1 | N | pass |
| `text.muted` | `bg.deep` | (1.5 stage 15b to 1.6a R2: the Trash icon's bin on the desktop, against its edge) | 7.68:1 | N | pass |
| `accent.light` | `bg.deep` | the full Trash icon's sheet on the desktop (1.5 stage 15b) | 13.61:1 | N | pass |
| `warning` | `bg.deep` | the full Trash icon's sheet on the desktop (1.5 stage 15b) | 8.97:1 | N | pass |
| `surface.active` | `bg.deep` | (1.5 stage 15b to 1.6a R2: a selected desktop icon's fill alone) | 1.19:1 | N | **fail alone**: a selected desktop icon also carried its `accent` bar, which passes (4.75:1 on `surface.active`); since 1.6a R3 it has the plate (section 6) |
| `surface.hover` | `bg.deep` | a desktop icon as a drop target (1.5 stage 15b) | 1.74:1 | N | **fail alone**: the drop target is shown by the pointer over it (the drag pointer and the badge at the pointer) and by its 1 dp `accent` frame, which passes (3.25:1 on `surface.hover`) |
| `accent.hover` | `surface.bar` | (1.5 stage 15f to 1.6a R2: the folder icon's back and tab on an icon-only taskbar button) | 7.77:1 | N | pass |
| `icon.tint.folder` | `surface.window` / `surface` / `surface.active` / `cell.sel` / `surface.hover` / `surface.bar` / `surface.side` / `row.sel` / `bg.deep` | the folder icon: the list, the grid, a selected cell or row, a drop target, the taskbar, the sidebar's folder places, selected or not, and the desktop against its 1 dp `bg.deep` edge (1.6a R3) | 6.69 / 6.91 / 5.97 / 5.03 / 4.08 / 7.32 / 7.03 / 5.54 / 7.11:1 | N | pass |
| `icon.tint.home` | `surface.window` / `surface` / `surface.active` / `cell.sel` / `surface.hover` / `surface.bar` / `surface.side` / `row.sel` / `bg.deep` | the home icon, in the same places (1.6a R3) | 9.52 / 9.85 / 8.50 / 7.17 / 5.82 / 10.42 / 10.02 / 7.89 / 10.13:1 | N | pass |
| `icon.tint.trash` | `surface.window` / `surface` / `surface.active` / `cell.sel` / `surface.hover` / `surface.bar` / `surface.side` / `row.sel` / `bg.deep` | the Trash icon, in the same places (1.6a R3) | 6.10 / 6.31 / 5.45 / 4.59 / 3.73 / 6.68 / 6.42 / 5.06 / 6.49:1 | N | pass |
| `icon.tint.page` | `surface.window` / `surface` / `surface.active` / `cell.sel` / `surface.hover` / `surface.bar` / `surface.side` / `row.sel` / `bg.deep` | the document icon (the page), in the same places (1.6a R3) | 11.48 / 11.88 / 10.25 / 8.64 / 7.01 / 12.57 / 12.08 / 9.52 / 12.22:1 | N | pass |
| `text.on.accent` | `icon.tint.folder` / `icon.tint.home` | the folder icon's emblems (the place folders' marks), the home icon's door and window (1.6a R3) | 7.34 / 10.45:1 | N | pass |
| `accent.pressed` | `icon.tint.page` | the text file icon's lines on its page (1.6a R3: `accent` was 2.16:1 on the page) | 3.56:1 | N | pass |
| `text` | `surface.side` / `row.sel` / `cell.sel` | This PC's icon in the sidebar, selected or not, and the This PC tree's icons; a drive's body in a selected grid cell or list row (1.6a R3) | 15.32 / 12.07 / 10.96:1 | N | pass |
| `text.muted` | `surface.side` / `row.sel` | This PC's chevron in the sidebar, its row selected or not (1.6a R3) | 7.60 / 5.99:1 | N | pass |
| `accent` | `surface.side` | the tree's memory icon's module; a sidebar place's drop frame (1.6a R3) | 5.59:1 | N | pass |
| `warning` | `surface.side` | the tree's memory icon's contacts (1.6a R3) | 8.87:1 | N | pass |
| `accent` | `row.sel` / `cell.sel` | the selection bar on the selected sidebar row; the bar on a selected list row or grid cell (1.6a R3) | 4.41 / 4.00:1 | N | pass |
| `row.sel` | `surface.side` | the selected sidebar row's fill alone (1.6a R3) | 1.27:1 | N | **fail alone**: the selected sidebar row also carries its `accent` bar, which passes (4.41:1 on `row.sel`) |
| `cell.sel` | `surface.window` | a selected list row's or grid cell's fill alone (1.6a R3) | 1.33:1 | N | **fail alone**: a selected list row and grid cell also carry their `accent` bar, which passes (4.00:1 on `cell.sel`) |
| `disabled` | `surface.window` | Back and Forward with nowhere to go (1.6a R3; a disabled control is exempt, and passes anyway) | 3.18:1 | N | pass |
| `accent.2` | `bg.deep` | the selected desktop icon's plate edge, as a token pair (1.6a R3; drawn at 0.75 over the wallpaper, the owner's decision: 0.60 was 2.68:1 at worst; part 10's labels check); the band (box selection) on the desktop (1.6a S4c; on the bare wallpaper at worst 4.10:1, part static's band check) | 10.13:1 | N | pass |

**Not under a rule (1.5 stage 12):** the colour icons' inner details (the folder's `accent.light` line, the file's folded corner, the Trash's slots, the link badge's disc against the icon under it: each icon is identified by its outline and emblem, which pass above); a button's resting `surface` fill and its 1 dp `border` edge (decorative: a button is identified by its icon and label, which pass); the Files window's dividers and the tooltip's `border.panel` frame. **The chosen view button** (List or Grid) is told by its `accent` edge on `surface.active` (`accent` on `surface.active` passes, 4.75:1), as a selected row by its bar.

**Cut items (1.6a R3):** an item cut to the clipboard is drawn dimmed, its icon at 0.70 over the background it lies on (a list row, a grid cell or a selected one; on the desktop, over the icon's own `bg.deep` silhouette, so the wallpaper never shows through it); its name is not dimmed. The contrast check judges every dimmed icon pixel against the pixel under it and requires at least 3:1 (N): at worst the folder at 3.90:1 on `surface.window` and 3.23:1 on `cell.sel` (0.50 was rejected: 2.65 and 2.36). **Translucent windows (1.6a R3):** a window's own `surface.window` and `surface.side` pixels are blended with the wallpaper alone at 0.72 (184/256), never with icons or windows under it; every text and icon pair above then passes against the wallpaper's brightest pixel (`#19598A`, the faint logo, at 1280x800 and larger; since 1.6a S4c `#195888`, a little darker, at 800x600 and 1024x768): `text` 12.02, `text.muted` 5.96, `text.muted2` 5.03, `accent` 4.39 (N; so `accent` is never text on a window), `danger.text` 4.88. Menus and dialogs stay opaque; a window being dragged stays translucent (1.6a R4, the owner's decision Q7).

**Not under a rule:** the logo in its gradient where it is not a control (the splash, the desktop, the About window: a logo, identified by the wordmark beside it); the one-pixel edges of windows, panels and the taskbar's top line, and the surfaces against the wallpaper (`surface.window`, `surface` and `surface.bar` on the wallpaper 1.12–1.22:1, `border.window` on `bg.base` 1.15:1): these edges are decorative, and each window, menu and the taskbar is identified by its title text, labels and controls, which pass above; dividers (decorative). **The active window** is told from the others by its title's colour (`text` against `text.muted`, both passing on `surface.window`) and by being on top. **The console's grid** keeps 1.2's VGA palette (its own colours, unchanged) and is outside this table.

## 13. Text fields, lists, grids and scroll bars (1.5 stage 10)

**1.6a R3 (the owner's decision, 25 Dec 2026): a narrow list hides columns.** While the Name column would keep under 120 dp (from 36 dp in to 8 dp before the shown columns), Modified is hidden first, then Type (the Trash's location), then Size, titles and texts with them; Files' 720 dp window shows them all, its 480 dp minimum Size alone (before, the columns ran over the icons and names there). **1.6a R3:** a selected list row or grid cell is filled with `cell.sel` (`accent` at 0.20 over `surface.window`, opaque) in place of `surface.active`, with the same `accent` bar; the grid's cells are 96 × 96 dp with 52 dp icons and names in the 12/400 face (section 14); an item in a cut has its icon drawn at 0.70 (section 12).

The toolkit's widgets for the Files app (docs/plans/1.5.md, C5; `kernel/display/ui_textfield.h`, `kernel/display/ui_list.h`). Every size is in dp at the screen's scale; the font is the console font, regular. *Chosen, not sampled* (the mockup shows none of them).

- **The text field:** 32 dp high, 4 dp corners, filled with `surface`; a 1 dp edge in `text.muted`, or, while it has the focus, a 2 dp edge in `accent`. The text in `text`, 8 dp from the left, centred vertically; the field scrolls sideways so the cursor stays visible. The cursor (only while focused): 2 dp wide, the font's height, in `text`, no blinking. It holds up to 255 bytes; a byte outside printable ASCII is shown as `?` and kept as it is. **Keys:** printable characters insert; Backspace, Delete, Left, Right, Home and End edit and move; Enter accepts, Esc cancels; Tab moves the focus out of the field; every other key with Ctrl or Alt held is taken by the field and does nothing (so it never reaches Files' items); the desktop's own keys (Alt+Tab, Alt+F4, the Super key) still come first. A click places the cursor. Since 1.5 stage 15d the field selects text and works with the text clipboard (Ctrl+X, Ctrl+C, Ctrl+V, Ctrl+A, its menu): section 18.
- **The list:** the window's `surface.window`; a header 28 dp high with the column titles in `text.muted` (Name 36 dp from the left; Size right-aligned; Type and Modified 8 dp into their columns) and a 1 dp divider in `border` under it; the columns from the right: Modified 144 dp, Type 112 dp, Size 80 dp, Name the rest. Rows 28 dp high: the item's icon (16 dp) in `text` 12 dp from the left, the name in `text` at 36 dp, the other columns in `text.muted` (Size right-aligned 8 dp before its column's end); a text too long for its place is cut and ends with `...`. **A selected row** is filled with `surface.active` and marked by a 2 dp `accent` bar along its left edge, 4 dp in from its top and bottom (as a menu row, section 9: the fill alone is too faint, section 12). **The focused row**, once the keyboard has moved the focus, has a 2 dp `accent` ring of radius 4 dp from 2 dp after the row's left end to 2 dp before its right end.
- **The grid:** cells 96 × 88 dp from the top left, as many per line as fit; the icon (48 dp) in `text`, centred across, 8 dp from the cell's top; the name in `text`, centred, 64 dp from the top, cut with `...` to the cell's width less 4 × 2 dp (1.5 stage 11, the owner's refinement: 88 dp at 100, 150 and 200 %, and clear of the focus ring at 125 %). **A selected cell:** the cell less 2 dp on every side filled with `surface.active` (4 dp corners), with a 2 dp `accent` bar 4 dp above that shape's bottom, 4 dp in from its sides. **The focused cell:** a 2 dp `accent` ring of radius 4 dp on that shape.
- **Selection and keys (both views):** a click selects one item, Ctrl+click toggles one, Shift+click selects the range from the last item clicked; a double click (the second press within 500 ms, within 4 dp, on the same item) or Enter opens; Up, Down, Home, End, Page Up and Page Down (and Left and Right in the grid) move the focus and select the focused item, with Shift the range; the wheel scrolls 3 rows (list) or one line of cells (grid) a notch.
- **The scroll bar:** a column 24 dp wide at the view's right (the targets' minimum, section 4), the whole column the target; only when the items do not all fit, a thumb 8 dp wide, centred in the column, with rounded ends (4 dp), in `text.muted`, in `text` on hover and while dragged; no track fill, no arrows. Its track is the column less 4 dp at the top and the bottom; the thumb's length is the track's share of the lines shown, at least 24 dp. A click above or below the thumb moves one page; dragging the thumb scrolls.

## 14. The Files window and the Text Viewer (1.5 stage 12)

**As built in 1.6a R3 (v0.3, the owner's GO of 25 Dec 2026, Q2 to Q5 and Q10; these rules replace the ones below where they differ; the full rules are in `kernel/display/ui_files.h`):**
- **The header (48 dp, no title bar, section 8):** Back, Forward and Up, 32 dp squares 8 dp down, 4 dp apart, from 8 dp in; the path field 8 dp after Up (radius 8 dp, `surface.side`, a 1 dp edge of `surface.side` mixed with white at 0.40; the home or Trash icon in its tint, This PC's colour icon), as wide as the room less 48 dp, at most 360 dp; the free header part after it (the grip, at least 48 dp); then the view's icon buttons, 32 dp squares 4 dp apart, ending 8 dp before the window buttons: in a folder New Folder, Cut, Copy, Paste, Move to Trash, View, `⋯`; in the Trash Restore, Restore all, Empty Trash, Delete permanently, View, `⋯`; in This PC Open, `⋯`; a 1 dp `border` line below. A header button has no resting fill; on hover `surface.hover`, while pressed `accent.pressed` (radius 8 dp); its 16 dp icon in `text`, `disabled` when greyed (Back and Forward with nowhere to go). Every button has a tooltip (`New Folder`, `Restore`, `Restore all`, `Empty Trash`, `Grid view` or `List view`, `More`, and the earlier ones). There is no command row, no List and Grid pair (View shows the other view's icon) and no Show hidden files box.
- **Narrow windows:** a button that would leave the path field under 160 dp or the grip under 48 dp folds into `⋯`, from the left (`⋯` and View never fold); folded buttons are the `⋯` menu's first rows. At 480 dp a folder shows View and `⋯`, and the path field takes the room left (115 dp, under its 160 dp only there).
- **The `⋯` menu (the Files menu style, 264 dp):** in a folder New File, Open (`Enter`), Rename (`F2`), a divider, Show hidden files (with its tick); in the Trash Show hidden files; in This PC Refresh (`F5`).
- **The sidebar (190 dp, `surface.side`):** FAVOURITES (the 11/600 heading face, `text.muted2`) above Home, Desktop, Documents, Downloads, Pictures, Music and Videos; PLACES above This PC (with its tree) and Trash; rows 32 dp, radius 7 dp; the icon in its kind's flat tint (section 2), the name in `text`; the current place `row.sel` with a 2 dp `accent` bar, its name in `text.selected`.
- **The content:** the grid's cells 96 × 96 dp, 52 dp icons, names in the 12/400 face 66 dp from the cell's top; a selected row or cell is filled `cell.sel` with its `accent` bar (section 13); a cut item's icon at 0.70 (section 12).
- **The status line:** `<n> items · <X> free on <mount>` (`1 item · ...`; the mount point of the folder shown: `/home` in Disk mode, `/` in Live mode) in `text.muted2`; a message about something that failed in `danger.text`.

The Files app's window (docs/plans/1.5.md, C5; `kernel/display/ui_files.h`, `ui_viewer.h`), with the owner's decisions on the mockup comparison (S12): button boxes, icons beside the labels, a checkbox, `accent` sidebar icons with a divider, a home icon in the path bar. Every size in dp at the screen's scale; the console font, regular. *Chosen, not sampled.*

- **The window:** 720 × 552 dp (480 dp until 1.5 stage 15c, the owner's decision: the This PC tree's rows fit; at most the area above the taskbar), resizable down to 480 × 320 dp, minimise and maximise; its client follows the window's size. Below the title bar: the Live bar (`Live mode: files are kept in memory only and are lost at restart.`) or the read-only bar (`/home is read-only: changes can't be saved.`), 28 dp, `surface`, text in `text`, a 1 dp `border` line under it.
- **The toolbar (40 dp):** Back, Forward and Up, 32 dp square buttons with their arrows; the path bar (a `surface` rounded rectangle with the home icon in `accent`, then the parts joined by ` > `, the parts in `text`, the separators and a starting `...` in `text.muted`; each part is a target); List and Grid with their icons.
- **The command row (40 dp):** New Folder, New File, Open and Rename with their icons, and `Show hidden files` with a checkbox at the right.
- **Buttons:** 32 dp high, 4 dp corners; which of List and Grid is chosen always follows the view shown (the owner's review, S12); resting: `surface` with a 1 dp `border` edge; hover `surface.hover`; pressed `accent.pressed`; greyed: the icon and label in `text.muted`. The icon (16 dp) 12 dp from the left, the label at 36 dp; Back, Forward and Up show their icon only, centred. **The chosen view** (List or Grid): `surface.active` with a 1 dp `accent` edge (never a solid `accent` fill with `text`, which is 3.42:1).
- **The checkbox:** a 16 dp box, 3 dp corners: off, a 2 dp `text.muted` frame; on, filled `accent` with the tick in `text.on.accent`. No resting fill around it.
- **Tooltips:** after the pointer rests 500 ms on Back, Forward or Up, its name with its key (`Back (Alt+Left)`, `Forward (Alt+Right)`, `Up (Alt+Up)`; the owner's decision, S12) in `text` in a `surface` box (4 dp corners, a 1 dp `border.panel` frame), 4 dp below the button.
- **The sidebar (168 dp, `surface`):** Home, Desktop, Documents, Downloads, Pictures, Music, Videos, then a 1 dp `border` divider (12 dp in from each side) and Trash, This PC; rows 32 dp, the stroke icon (16 dp) in `accent` at 12 dp, the label at 36 dp in `text`; the current place `surface.active` with a 2 dp `accent` bar on its left; places of later stages in `text.muted`.
- **The content:** the list or the grid (section 13); a folder cut at 1,000 items ends with the row `Showing the first 1000 items of this folder.`; the info panel (the 48 dp icon, the rows Name, Size, Type, Modified, `No app can open this file yet.` and a Close button); the rename field (section 13) over the item's name.
- **The status line (28 dp):** `<n> items, <X> free` (`1 item, <X> free`) in `text.muted`; a message about something that failed in `danger`.
- **The Text Viewer:** 640 × 480 dp, resizable down to 320 × 240 dp; the file's name as its title; `Only the first 64 KiB are shown.` in a bar like the Live bar when the file is longer; the text in `text` from 8 dp in, lines wrapped at the window's width, tabs every 8 columns, every byte outside printable ASCII but newline and tab shown as `?` and never interpreted; the scroll bar of section 13.
- **Not in 1.5** (recorded for later, the owner's S12 decisions): chevron separators drawn as icons in the path bar; larger grid icons or an icon-size slider; a solid-`accent` chosen button.

## 15. The Trash, the clipboard, the question panel and the Files menus (1.5 stage 13)

The S13 additions to the Files window (docs/plans/1.5.md, C6, note (13); the S13 decisions D1-D5 and Q1-Q9; `kernel/display/ui_files.h`, `ui_menu.h`, `ui_textfield.h`, `ui_list.h`):

- **The command row in a folder:** New Folder and New File keep their labels; 12 dp after New File six 32 dp square buttons, 4 dp apart, each with its stroke icon only: Open, Rename, Cut, Copy, Paste, Move to Trash (Q1). Their tooltips (after a 500 ms rest, as Back's): `Open (Enter)`, `Rename (F2)`, `Cut (Ctrl+X)`, `Copy (Ctrl+C)`, `Paste (Ctrl+V)`, `Move to Trash (Delete)`. Paste is greyed while the clipboard is empty.
- **The Trash view:** the sidebar's Trash is a place (its icon in `accent`, its label in `text`); the command row holds Restore, Restore all and Empty Trash (labelled) and, 12 dp after them, the square Delete permanently (`Delete permanently (Delete)`); the list has three columns (Q4): Name, Original location (192 dp: the folder in the path bar's words, `Home > Documents`, clipped at the start with `...`; `(unknown original location)` when the info file is missing or refused) and Deleted (`YYYY-MM-DD hh:mm`, or `(unknown date)`).
- **The question panel (Q2):** inside the Files window, in place of the list: the question in `text` in one or two lines at 24 dp, the buttons 88 dp down: Cancel (96 dp, the power dialog's secondary style) and the action (128 dp, its primary style, bold, last); Cancel focused, the focus ring when the keyboard opened it; Esc cancels, Tab moves the focus, Enter presses the focused button.
- **The rename field's selection (D1):** when the field opens (New Folder, New File, F2, Rename) the whole name is selected: the shown bytes on an `accent` box, one font height high, in `text.on.accent` (5.10:1), no cursor. A typed character replaces the name; Backspace and Delete empty the field; Left, Right, Home, End or a click end the selection.
- **The Files menus (D5):** the menu style of section 9, 264 dp wide, no header, 36 dp rows and 1 dp dividers: the item's (Open, Cut, Copy, Paste, Rename, Move to Trash, Properties), the empty space's (New Folder, New File, Paste, Show hidden files), the Trash item's (Restore, Delete permanently, Properties) and the Trash's empty space (Restore all, Empty Trash, Show hidden files). A row's key hint (`Enter`, `Ctrl+X`, `Ctrl+C`, `Ctrl+V`, `F2`, `Delete`, `Alt+Enter`) in `text.muted`, right-aligned 16 dp before the edge; a greyed row's icon and label in `text.muted`, never selected; Show hidden files shows the tick (the check icon) when on. Opened by a right click (at the pointer), the Menu key or Shift+F10 (at the selected item, or the content's top left); moved left and up to stay on the screen and above the taskbar; closed by Esc, a click outside or a row chosen.
- **The icons (section 5's second table):** cut (scissors), copy (two pages), paste (a clipboard) and restore (an arrow back); Move to Trash, Empty Trash and Delete permanently use the trash place's icon, Properties the about icon.
- **The path bar in the Trash view:** the trash place's icon in `accent` in place of the home icon.
- **Not in S13:** drag and drop and box selection (note (14): S14).

## 16. This PC, box selection and drag and drop (1.5 stage 14b)

The S14 additions to the Files window (docs/plans/1.5.md, C5, notes (12), (14), (15); `kernel/display/ui_files.h`, `ui_list.h`, `files_app.h`):

- **This PC** (the sidebar's last place, now a place: its icon in `accent`, its label in `text`): the command row holds only the Open square, at the row's start; the path bar shows the This PC colour icon and `This PC`; List, Grid and Up are greyed. The content (`surface.window`) holds a card per storage area, 16 dp in from the content's top left, 64 dp high, at most 480 dp wide, 8 dp apart: a rounded rectangle (6 dp corners) filled `surface` with a 1 dp `border` edge; on hover `surface.hover`; selected `surface.active` with a 1 dp `accent` edge. The icon (48 dp) at 8 dp; the name in `text` at 68 dp; a 200 × 8 dp bar (4 dp corners) whose track is `border` and whose used part is `accent` (`text.muted` when read-only); under it the figures `<U> used, <X> free of <Y>` in `text.muted`, or in `text` on a hovered card (`text.muted` on `surface.hover` is 3.87:1, below the text rule). A card without figures (`No disk in use`, `CD drive: not used`) shows its name alone, centred down. The cards: `Memory (Live): /, /tmp` in Live mode or `Memory: /, /tmp` in Disk mode; `Disk <port> '<label>': /home` (` (read-only)` added when it is) or `No disk in use`; `CD drive: not used` only when the AHCI scan found an ATAPI device. The memory card opens `/`, the disk card `/home`. The new colour icons (section 5): This PC (a monitor), the disk (a drive with a slot and an `accent` light), the memory (an `accent` module with `bg.deep` chips and `warning` contacts), the CD drive (a `text.muted` disc).
- **Box selection:** a press on empty space and a move of 4 dp or more draws the band, a 1 dp `accent` frame without fill (5.17:1 on `surface.window`, 4.28:1 over a selected row; the desktop's own band is `accent.2` since 1.6a S4c, section 12), clipped to the list's body; rows or cells it touches are selected (Ctrl adds to the selection there was); the view scrolls a line every 100 ms while the pointer is above or below the list; Esc puts the selection back.
- **Drag and drop:** a press on an item and a move of 4 dp or more drags the selection (a press on an item already selected keeps the selection until the release). The target, a folder row or cell, or a sidebar place, is filled `surface.hover` with a 1 dp `accent` frame (3.04:1), a target row's Size, Type and Modified texts in `text` (`text.muted` is 3.87:1 on `surface.hover`, below T); the pointer shows drag move, drag copy (Ctrl, or another filesystem) or not allowed (section 11); a badge follows the pointer, 16 dp right and 20 dp down: a rounded rectangle (4 dp corners) filled `surface` with a 1 dp `border.panel` frame, the first item's icon (16 dp) and its name, or `<n> items`, in `text`, cut to 160 dp. At most 64 items a drag (`Only 64 items can be dragged at once.`). Esc cancels; nothing is dropped out of the Trash view, onto a file or link, into the folder shown, into an item itself or a folder inside it, or into a read-only place.

## 17. Right-click everywhere and the This PC tree (1.5 stage 15c)

The S15c additions (docs/plans/1.5.md, note (17); `kernel/display/ui_menu.h`, `ui_menus.h`, `ui_files.h`):

- **The rule:** every area shows, on a right press, a working menu or nothing; a row that cannot work is left out (each case is its own menu), never greyed; a row is greyed only when it cannot act on what is selected now. The Menu key and Shift+F10 open the same menu at the focused item; Alt+Space opens the focused window's menu below its title bar's left end. All these menus are drawn as the Files menus (section 15): 264 dp wide (the taskbar's 304 dp), no header, 36 dp rows, key hints in `text.muted`.
- **The window menus** (a title bar, which raises and focuses its window first; Alt+Space; a taskbar button): Minimise, Maximise, then a divider and Close (hints Super+Down, Super+Up, Alt+F4); a maximised window: Restore (the unmaximise icon), Minimise, Close; a window without the maximise button: Minimise, Close; without either: Close. A minimised window's taskbar button: Restore (the restore icon), Maximise, Close, or Restore, Close.
- **The taskbar's menu** (its empty part; not on the M button, a window button or the clock): Show the desktop, Minimise all, Restore all (Super+D, Super+M, Super+Shift+M); Show the desktop greyed with no window shown and nothing to restore, Minimise all with no window shown, Restore all when Super+M kept nothing. A right press on the M button opens the M menu, as its left click.
- **This PC's menus:** a card that opens (the memory, a disk): Open, then a divider and Properties (Enter, Alt+Enter); the empty space: Refresh (F5); the cards that open nothing have no menu. **A card's Properties** is an info panel as an item's (section 14): the card's colour icon (48 dp), the rows Name, Type (ext2, ext2 (read-only), or Memory (RAM filesystem)), Mounted at, Used, Free and Total, then the card's bar (200 × 8 dp, its track `border`, its used part `accent`, `text.muted` when read-only) and Close.
- **The locations' menus:** a sidebar place: Open, then a divider and Properties (Files at the place's parent with its info panel); the Trash: Open, Empty Trash (greyed when the Trash is empty; asked in the desktop's dialog, as the Trash icon's); This PC: Open. A path bar part: Open and Properties; the folder shown: Properties; `/`: Open (shown: no menu).
- **The This PC tree:** This PC's row shows a chevron (16 dp, `text.muted`) 28 dp before its right end, `>` while folded, `v` (chevron_down, a stroke icon of the second table) while unfolded; a click on its last 36 dp folds or unfolds it; it is folded when the desktop starts and stays as last set until the power-off. Unfolded, every storage area is a row under This PC (the memory, the disk or `No disk in use`, the CD drive; at most three), 24 dp high (the places stay 32 dp; the owner's decision, with the window's 552 dp, so the three rows fit the default window): the colour icon (16 dp) at 28 dp and the name in `text` at 52 dp, both centred down (`Memory`; a disk by its label, or `Disk <port>`; `No disk in use`; `CD drive`), cut with "..." 8 dp before the row's end. The rows are drawn and hit inside the sidebar only: a row past its bottom (a shorter window) is cut there, never drawn over the status bar. A click on a row whose card opens opens it as its card does, a right press gives the card's menu; a row whose card opens nothing (`No disk in use`, `CD drive`) has no click and no menu, as its card. The rows are never the current place: no selection, hover or focus ring; their pairs are `text` and the icons on `surface`.

## 18. Text selection, the text clipboard and the Console window's colours (1.5 stage 15d)

The S15d additions (docs/plans/1.5.md, note (17)(c); `kernel/display/ui_textclip.h`, `ui_textfield.h`, `ui_viewer.h`, `ui_console.h`), recorded here in stage 18a:

- **The text clipboard:** one text clipboard, separate from Files' clipboard of items, at most 4 KiB; a longer text is refused whole and the clipboard keeps what it held. It lasts from the desktop's start to the power-off.
- **The text field:** a part of the text may be selected: Shift with Left, Right, Home or End; a click sets the cursor, a drag extends the selection, a double click selects the word under the pointer (letters, digits and `_`; spaces; any other byte a word of its own). Ctrl+X, Ctrl+C, Ctrl+V and Ctrl+A, and the field's menu (Cut, Copy, Paste, Delete, Select all), use the text clipboard. A typed character replaces the selection; Backspace and Delete remove it. Paste puts in the clipboard's first line only (its printable characters, never a line break, so never Enter). **The picture:** the selected bytes on an `accent` box, one font height high, in `text.on.accent` (5.10:1, as section 15's rename field), the others in `text`; no cursor while a selection exists.
- **The Text Viewer:** a drag selects (a press sets one end, the drag moves the other); Ctrl+A selects the whole file shown, Ctrl+C copies the selection as shown (printable ASCII as itself, a line feed and a tab kept, any other byte as `?`; more than 4 KiB copies nothing). **The picture:** a selected byte's columns (a tab's too) filled `accent`, its character in `text.on.accent`, as the text field's.
- **The Console window:** a drag selects cells in reading order; Ctrl+Shift+C copies them (a line feed between rows, each row's trailing spaces left out, any byte outside printable ASCII as `?`), Ctrl+Shift+V types the clipboard's first line at the prompt. **The picture:** the selected cells in reversed colours (each cell's foreground and background swapped), no cursor; no new token.
- **Copy as path** (Files' and the desktop's item menus, Ctrl+Shift+C on items; not in the Trash): the selected items' absolute paths into the text clipboard, one a line, a line feed between lines; a path holding a space in double quotes, nothing else escaped. If the paths do not fit in 4 KiB nothing is copied.

**The Console window's 16 colours** (the full-screen console's and the Console window's grid; section 12 does not cover it). The grid keeps the VGA text palette of 1.2: each colour is a 6-bit DAC value (0 to 63 a channel) widened to 8 bits as `v × 4 + v ÷ 16` (`fbcon_rgb6`). Six slots the rest of the kernel does not use hold the boot screen logo's gradient, dark blue to cyan (`kernel/logo.c`, written at every boot by the boot screen's header, before the desktop starts), so the Console window shows those six as the gradient, not as the VGA defaults. The console sets no colour of its own: its text keeps the colour the boot screen last set. These colours are not tokens: the Console's text area stays dark in the Light theme too, only its title bar follows the theme (the owner, 13 December 2026; section 19).

| Slot | VGA name | VGA default (6-bit) | Shown | Note |
|---|---|---|---|---|
| 0 | black | 0, 0, 0 | `#000000` | the boot screen's background |
| 1 | blue | 0, 0, 42 | `#0041CB` | the logo's gradient, step 1 (0, 16, 50) |
| 2 | green | 0, 42, 0 | `#00AA00` | |
| 3 | cyan | 0, 42, 42 | `#00AAAA` | |
| 4 | red | 42, 0, 0 | `#AA0000` | |
| 5 | magenta | 42, 0, 42 | `#0065FF` | the logo's gradient, step 2 (0, 25, 63) |
| 6 | brown | 42, 21, 0 | `#008EFF` | the logo's gradient, step 3 (0, 35, 63) |
| 7 | light grey | 42, 42, 42 | `#AAAAAA` | the boot screen's labels |
| 8 | dark grey | 21, 21, 21 | `#14B2FF` | the logo's gradient, step 4 (5, 44, 63) |
| 9 | light blue | 21, 21, 63 | `#28D3FF` | the logo's gradient, step 5 (10, 52, 63) |
| 10 | light green | 21, 63, 21 | `#55FF55` | |
| 11 | light cyan | 21, 63, 63 | `#55FFFF` | |
| 12 | light red | 63, 21, 21 | `#FF5555` | |
| 13 | light magenta | 63, 21, 63 | `#41EBFF` | the logo's gradient, step 6 (16, 58, 63) |
| 14 | yellow | 63, 63, 21 | `#FFFF55` | |
| 15 | white | 63, 63, 63 | `#FFFFFF` | |

## 19. The Light theme (1.6a stage S4b)

Madire OS has two themes: **Dark** (the default: sections 2 and 12) and **Light**. Both use the same tokens, shapes, sizes, glass strengths (Subtle 0.86, Medium 0.72, Strong 0.625) and rules; only the values below differ. The colours are in `kernel/display/tokens_light.h`, the amounts in `kernel/display/ui_theme.c`; part static's check compares both with these tables.

**The Light palette v2** (the owner, 1 January 2027):

| Token | Light | Use in Light |
|---|---|---|
| `bg.deep` | `#F4F8FD` | the edge around the desktop's icons, the ground names are judged on |
| `bg.base` | `#E3EDF9` | |
| `bg.low` | `#D3E1F2` | |
| `surface` | `#FFFFFF` | menus, dialogs, fields |
| `surface.bar` | `#F3F7FC` | the taskbar, the M panel |
| `surface.active` | `#DDE9F8` | the selected row, hover on the bar |
| `accent.glow` | `#029FF8` | as in Dark |
| `accent.light` | `#0E6F86` | |
| `accent.deep` | `#023CA1` | as in Dark |
| `glow.hot` | `#FDFCFD` | as in Dark |
| `danger` | `#D92D2D` | |
| `success` | `#15803D` | |
| `warning` | `#9A5B00` | |
| `border.window` | `#B4C4DA` | |
| `border.inactive` | `#CBD6E5` | |
| `border.panel` | `#BFCDE0` | |
| `surface.bar.edge` | `#C3D0E2` | |
| `danger.pressed` | `#AD2424` | |
| `surface.window` | `#F8FAFD` | windows |
| `border` | `#CDD8E6` | |
| `accent` | `#0F62C4` | |
| `text` | `#0F1B2D` | |
| `text.muted` | `#45566F` | |
| `text.on.accent` | `#FFFFFF` | |
| `accent.hover` | `#0D56AC` | darker than `accent` (in Dark it is lighter) |
| `accent.pressed` | `#4A93E6` | |
| `surface.hover` | `#C3D8F1` | |
| `text.muted2` | `#50617A` | |
| `accent.2` | `#075A6E` | the open dot, the selected icon's edge |
| `text.selected` | `#0A4FA3` | |
| `surface.side` | `#EBF1F9` | the sidebar |
| `switch.off` | `#6B7B93` | |
| `disabled` | `#8090A5` | |
| `text.on.danger` | `#FFFFFF` | |
| `danger.text` | `#B42318` | |
| `icon.tint.folder` | `#1263BE` | |
| `icon.tint.home` | `#0B6E86` | |
| `icon.tint.trash` | `#50617A` | |
| `icon.tint.page` | `#33445C` | |
| `row.sel` | `#D0DFF2` | |
| `cell.sel` | `#D2E1F3` | |

**The amounts** (of 256: how much of the colour is mixed over what is under it) and the two colours that are not tokens:

| Amount | Dark | Light | Where |
|---|---|---|---|
| `edge` | `#FFFFFF` | `#0F1B2D` | the colour of the three edges below |
| `edge.m` | 102 | 128 | the M button's edge |
| `edge.tile` | 102 | 64 | a taskbar, M panel or App grid tile's edge |
| `edge.path` | 102 | 102 | Files' path field's edge |
| `dot.minimised` | 128 | 184 | a minimised window's open dot |
| `plate` | 72 | 46 | a selected desktop icon's plate (`accent`) |
| `cut` | 77 | 51 | a cut item's icon towards its ground |
| `shadow` | 102 | 46 | the windows', the dialogs' and the taskbar's shadow (black) |
| `label.shadow` | `#000000` | `#FFFFFF` | under the desktop icons' names, at 128 |

**The wallpaper in Light:** the Glow's three stops are `#F6FAFF`, `#DCE8F7` and `#BDD0E8` at the places of Dark's (0, 97 and 205 of 256). The faint logo has the same shape, outline, place and opacity (26 of 256) as in Dark and passes through the same six colours, but the colour changes evenly between them: on a light ground the six steps showed as strips (the owner, 1 January 2027). Since 1.6a S4c Dark's faint logo is even in the same way; the splash's and About's full logo keeps its six colours.

**What does not change with the theme:** the apps' tile colours and the white icons on them; a colour icon on a slate tile (a pinned folder or file), which keeps its Dark tints because the tile is dark in both themes; a pressed tile (0.12 toward black); the Console's 16 colours (section 18); the pointer; the boot screen and the splash.

**Contrast in Light:** every pair of section 12 whose result is "pass" also passes its rule in Light, computed from the table above (part static computes each row; `tests/unit/test_ui_theme.c` and `test_ui_contrast.c` the tiles, the edges and the glass over the Light wallpaper). The lowest text pair is at least 4.50:1, the lowest icon or control pair at least 3.00:1.

**The accents (1.6a S4c, R-25):** one of eight, chosen in Settings; **Blue is the default and is the tables' own colours.** Another accent changes exactly these seven tokens, to the set of its theme (`kernel/display/ui_theme.c`; part static's check compares it with this table). Every passing pair of section 12 that names one of the seven passes its rule with every accent in both themes.

| Accent | Theme | `accent` | `accent.hover` | `accent.pressed` | `surface.hover` | `text.selected` | `row.sel` | `cell.sel` |
|---|---|---|---|---|---|---|---|---|
| Blue | Dark | `#1E90FF` | `#56ABFF` | `#166CBF` | `#143F75` | `#5CB8FF` | `#102B4C` | `#133257` |
| Teal | Dark | `#14B8A6` | `#4FCABC` | `#0D786C` | `#12495F` | `#4FCABC` | `#0E333D` | `#123A46` |
| Green | Dark | `#3FB950` | `#6FCA7C` | `#297A34` | `#1C4949` | `#6FCA7C` | `#16332E` | `#1A3A35` |
| Amber | Dark | `#F0A020` | `#F4B858` | `#916013` | `#49433D` | `#F4B858` | `#362F25` | `#3D352B` |
| Orange | Dark | `#FF8A4C` | `#FFA779` | `#A15730` | `#4C3E48` | `#FFA779` | `#382B2D` | `#403134` |
| Rose | Dark | `#FF7A90` | `#FF9BAC` | `#A74F5E` | `#4C3A59` | `#FF9BAC` | `#382839` | `#402E42` |
| Purple | Dark | `#B08CFF` | `#C4A9FF` | `#755DAA` | `#393E75` | `#C4A9FF` | `#2A2B4D` | `#313258` |
| Slate | Dark | `#94A9C4` | `#AFBED3` | `#5E6C7D` | `#324566` | `#AFBED3` | `#253042` | `#2B374C` |
| Blue | Light | `#0F62C4` | `#0D56AC` | `#4A93E6` | `#C3D8F1` | `#0A4FA3` | `#D0DFF2` | `#D2E1F3` |
| Teal | Light | `#0B6B62` | `#095D55` | `#5A9B95` | `#C1D9D9` | `#095750` | `#D0E1E7` | `#D1E3E4` |
| Green | Light | `#1B6E2E` | `#176028` | `#649C71` | `#C5DACD` | `#165A25` | `#D2E1E0` | `#D4E3DB` |
| Amber | Light | `#8A5200` | `#784700` | `#AF8952` | `#DFD3C3` | `#714300` | `#DFDEDB` | `#E6DED3` |
| Orange | Light | `#A8430B` | `#933A09` | `#C47F59` | `#E6D0C5` | `#893609` | `#E3DCDC` | `#EBDCD5` |
| Rose | Light | `#B4234A` | `#9D1E40` | `#D0748C` | `#E8C8D4` | `#931C3C` | `#E4D8E4` | `#EDD7E0` |
| Purple | Light | `#6B3FC4` | `#5D37AB` | `#9D80D8` | `#D8CFF0` | `#5733A0` | `#DCDBF3` | `#E1DBF4` |
| Slate | Light | `#44597A` | `#3B4D6A` | `#8290A6` | `#CFD5DF` | `#374864` | `#D7DFEA` | `#DAE0E8` |

**The backgrounds (1.6a S4c, R-25):** the Madire wallpaper (the default), or one plain colour with no logo, in the version of the theme in use (`kernel/display/wallpaper_core.c`). The desktop's icon names keep at least 4.5:1 on every one.

| Background | Dark | Light |
|---|---|---|
| Night | `#0B1220` | `#C6D3E8` |
| Ocean | `#16406E` | `#CFE0F4` |
| Pine | `#0F4440` | `#CFE6DF` |
| Sand | `#3D3222` | `#EFE6D6` |
| Clay | `#4A2A20` | `#F3DDD3` |
| Rose | `#4A1F32` | `#F3DAE2` |
| Plum | `#3B1F4A` | `#E6DAF0` |
| Graphite | `#2B3442` | `#E2E6EC` |

**The switch (1.6a S4c, R-24):** 40 x 22 dp, fully round, a 16 dp knob 3 dp inside it: on, `accent` with the knob in `text.on.accent` at the right; off, `switch.off` with a white knob at the left. White on the Dark accents would be only 2.15 to 3.24:1.

**Choosing them:** Madire Settings (the M panel's tile Settings, or Super+I) changes the theme, the accent, the background and the glass strength at once and saves them; the Console's `theme light` and `theme dark` do the same for the theme. In Live mode, or with `/home` read-only, a change lasts until the computer restarts.
