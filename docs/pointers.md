# The Madire Pointer Standard

**Version:** v0.1 (Madire OS 1.5 stage 18a): every pointer of 1.5 and the pointers later milestones plan ([plans/1.5.md](plans/1.5.md), notes (11), (12)(b) and (14)). The drawings, sizes and colours are in the [Madire Design Guide](design/design-guide.md), section 11.

## 1. Rules

- **Madire's own shapes:** stroke-style drawings on a 1 dp grid with a 1 dp `bg.deep` edge around `text` strokes, under standard names; never copied from Windows, macOS or KDE cursor themes.
- **Each pointer has a hot spot** (the point that acts) and is scaled in dp, as the display scale says.
- **The normal arrow stays pixel-identical** to 1.2's (a 12×18 dp arrow, white with a dark outline).
- **Animated pointers** are turned by the timer and never block input.
- **Each new shape gets its own check** (a reference scene) in the milestone that adds it.
- **Keeping this standard current:** a milestone that adds or changes a pointer updates this file in the same milestone.

## 2. The pointers of 1.5

| Pointer | Size (dp), hot spot | When it shows | Since |
|---|---|---|---|
| Arrow | 12×18, (0, 0) | everywhere else; also while a menu or dialog is open | 1.2 |
| Resize east-west | 16×9, (8, 4) | over a window's left or right grab band, and while resizing by it | 1.5 S14b |
| Resize north-south | 9×16, (4, 8) | over the top or bottom grab band | 1.5 S14b |
| Resize diagonal (falling, rising) | 13×13, (6, 6) | over the top-left or bottom-right corner (falling), the top-right or bottom-left corner (rising) | 1.5 S14b |
| Move | 17×17, (8, 8) | while a window is dragged by its title bar | 1.5 S14b |
| I-beam | 7×18, (3, 9) | over a rename field (Files and the desktop's icons) | 1.5 S14b (Files), S15b (the desktop) |
| Hand | 14×18, (5, 0), an `accent` cuff line | over a part of Files' path bar | 1.5 S14b |
| Busy | 22×22, (0, 0): the arrow with a ring of eight dots, the leading dot in `accent`, 8 frames of 125 ms | over Files while an action runs or a folder has been read for 200 ms or more, over the Text Viewer while its file is read; drawn once (not turned) at Shut down and Restart | 1.5 S14b |
| Drag move | 22×22, (0, 0): the arrow with a page | during a drag that moves | 1.5 S14b |
| Drag copy | 22×22, (0, 0): the arrow with an `accent` disc and a `bg.deep` plus | during a drag that copies (Ctrl, or another filesystem) | 1.5 S14b |
| Not allowed | 22×22, (0, 0): the arrow with a `danger` circle and slash | during a drag over a place that refuses the drop | 1.5 S14b |

**The order when several apply** (the first that applies wins): a Files drag (wherever the pointer is); a window dragged by its title bar (move); a resize (its edge's pointer); a menu or dialog open (the arrow); over a window's grab band (its edge's pointer); over the Files window (busy, the I-beam, the hand); over the desktop (the I-beam over a rename field); otherwise the arrow.

## 3. Later pointers (planned; each with its milestone)

| Pointer | When it will show | Milestone |
|---|---|---|
| Drag link | a drag that makes a shortcut (a folder dragged onto the desktop) | v1.6 (desktop shortcuts) |
| Wait (app not responding) | over a program's window that stops answering | v1.6 (the window interface for programs) |
| Crosshair | choosing an area in Screenshot | v1.6b (Screenshot) |
| Location / target | a colour picker | with its app |
| Precision select | design apps | later |
| Zoom in, zoom out | Picture Viewer | v1.6b (Picture Viewer) |
| Help | the help system | later |
| Pen | pen and tablet input | later |
| Grab, grabbing | dragging content inside a view | later |

## 4. Settings

| Setting | Where | Milestone |
|---|---|---|
| Pointer size and contrast | Settings → Accessibility | v1.6b |
| **Pointer choices** (other pointer schemes the user picks, each Madire's own drawings, every scheme with every pointer above and the same hot spots) | Settings → Personalization (the owner, 2026-12-12: "later") | later |
| Pointer speed, double-click speed, swap buttons | Settings → Devices | v1.6b |
