# Working rules for Madire OS

These rules apply to every coding agent (Codex, Claude Code and others) and every person changing this repository. The project owner approves every plan, stage and commit.

## 1. Before you start

- **Only one coding agent works on the repository at a time.** Never start while another agent may still be working on it.
- **The builder (since 1.5 stage 14b, the owner's decision, 2026-11-27) is Claude Code in VS Code on the laptop the owner chooses (currently the owner's personal laptop), the only writer, one session at a time:** never two sessions writing at once; it works on `wip/<version>`, pushes without force and never merges.
- **Optional read-only reviewer.** The owner may ask a second agent to review plans, diffs or results. A reviewer only reads (the repository, logs, reports) and reports its findings to the owner; it never edits files, runs builds or tests that change anything, commits, pushes, or uses the Codespace or the VM. Its findings are proposals: the builder acts on them only after the owner's approval.
- **When the builder changes** (for example from one coding agent to another), the outgoing builder commits and backs up everything with an honest TESTED / NOT TESTED message and leaves a handover note (state, plan and decisions, next stage, watch items); the incoming builder reads it, verifies the state, and reports before acting.
- **Read [docs/PROGRESS.md](docs/PROGRESS.md) first**, then this file: current state, decisions, known limitations and what comes next.
- **Verify the state before acting**, and report any difference instead of changing it:
  - the repository: branch, `git status`, the last commits on `main` and on the `wip/<version>` branch, against what the last report or handover says;
  - `MadireOS-Test` is now the owner's QEMU launcher outside the repository, for owner trials only (host memory threshold 2,048 MB); section 6's VirtualBox rules wait for the owner's decision before S17.

## 2. Milestone discipline

- Plan → owner's review → approval → incremental stages with stop points → unit tests → QEMU → VirtualBox → one commit → push → tag → **STOP**.
- Never start the next milestone, or the next stage after a stop point, without approval.
- **Design changes are raised before they are implemented**, even when a test finds the need for them. A short stop is fine.
- **Every approved milestone plan is saved in `docs/plans/`** (`docs/plans/<version>.md`) when it is approved: the plan text as approved, with the decisions taken on it and later approved changes noted at the top.
- **README and screenshots updated to the new version** (since 0.13): every milestone updates README.md (the current version, what the milestone added, the test figures, the roadmap summary) and its screenshots, in the milestone commit. **README screenshots come from Madire OS itself** (since 1.5 S18a, the owner's decision, 2026-12-12), taken as QEMU screendumps of the milestone's tested ISO on the builder's laptop (no host details, Madire only), since VirtualBox results return as text only.

## 3. Commands

- Whenever a milestone adds, changes or removes a command, [docs/commands.md](docs/commands.md) (the Madire OS Command Standard, MOCS) is updated **in the same milestone**: status, level, purpose and foundation. The MOCS version goes up by one step each time (v0.1 → v0.2 → …).
- New commands follow the MOCS rules: one meaning per name, a level (CORE, SYSTEM or APPLICATION), support for `--help`, and a confirmation or a clear warning before any destructive action.
- **Secret input (binding):** No milestone may add a password or other secret prompt without implementing secret-input mode in the same milestone: key events never logged (even with `keylog`), the line not echoed to serial or `dmesg`, not stored in history, and shown as `*` on screen.
- **Key logging stays off by default** (since 0.9.2): key events reach the serial log and `dmesg` only with the boot option `keylog` (a whole word) or during the keyboard diagnostics, for tests. Never log secret input, never add another path that logs typed text, and never use `keylog` where secrets are typed.

## 4. Protected files

- Each milestone plan lists the protected files it must change, with a justification for each; never change a protected file without that justification and approval.
- Check every stage with the protected-file check: `git diff --name-only <baseline> -- <listed paths>`, where the baseline is the latest milestone tag (for 1.6 it is `v1.5`, the commit `2c33083`; for 1.5 it was `v1.4`, the commit `28ef17d`; for 1.4 it was `v1.3`, the commit `1df03b3`; for 1.3 it was `v1.2`, the commit `d9bf065`; for 1.2 it was `v1.1`, the commit `407275b`; for 0.12 it was `3a347a2`, the `v0.11` commit).
- Protected in 0.9 (unchanged unless noted): `kernel/memory/memory.c` (changed in 0.9 by an approved, mechanical preemption guard), `kernel/memory/heap.c`, `kernel/memory/reserve.c`, `kernel/memory/pmm.c`, `kernel/memory/mmap.c` and `kernel/memory/mmap.h`, `kernel/memory/memtest.c`, `kernel/timer.c` (changed in 0.11 by the approved lock-free `timer_ticks()` read), `kernel/arch/x86/irq.c`, `kernel/arch/x86/pic.c`, `kernel/devtest.c`, `kernel/bootscreen.c` and `kernel/bootscreen.h`, all of `drivers/`, `kernel/input/`, `kernel/console/textbuf.c`, `kernel/console/lineedit.c`, `kernel/shell/parser.c`, `kernel/shell/cpuinfo.c`, `kernel/logo.c`, `kernel/arch/x86/cmos.c`, `kernel/arch/x86/io.h`, `kernel/multiboot.h`, `tests/unit/test_shell.c`, `tests/unit/test_mmap.c`, `tests/unit/test_reserve.c`, `tests/memory_check.py`, `tests/qmp_keys.py`. Also protected since 0.12: `AGENTS.md` itself and `docs/plans/` (all approved milestone plans). Also protected since 1.2: `.github/workflows/regression.yml` (section 5: changing it needs the owner's approval).

## 5. Tests

- Every milestone plan must list **every** existing check that contains a version string (not only the named version checks), since a version bump changes them all.
- Never reduce existing test coverage. Explain every changed check (what it checked before, what it checks now, and why it still proves the same fact). Lists of expected failures are exact and agreed in advance.
- **The official regression runs on GitHub Actions (since 0.12)**, on a committed and pushed commit given as a full SHA, started with `scripts/actions-regress.ps1 -Dispatch` or `gh workflow run regression.yml --ref main -f ref=<full SHA>` (sharded by default, about 20 minutes), then, once it has finished, collected with `scripts/actions-regress.ps1 -Collect <run id>` or `gh run download <run id>` into `build/regression/<run id>/` (**collect every run used as evidence**). Don't poll a run for long inside a turn. The workflow (`.github/workflows/regression.yml`, on `main`) is started by hand only, reads the repository only, uses no secrets, emulates with TCG only and pins every action to a commit SHA; changing it needs the owner's approval. The procedure is in [docs/development.md](docs/development.md).
- **No Actions run is started while a decision from the owner is open.** Wait for the answer first, even if the run seems independent of it.
- **QEMU timing evidence comes from GitHub Actions only:** QEMU timing, stress and kernel-margin results count only from GitHub Actions (QEMU 8.2.2, gcc 13).
- **The WSL full pre-check (since 1.5 S18a, the owner's decision, 2026-12-12; WSL allowed as a pre-check since 2026-12-08):** before EVERY commit that changes code or tests, the builder runs, in WSL (Ubuntu) on the builder's laptop, on a fresh copy of the commit's tracked files, the full pre-check: `make all`, `make -j4 unit` (since 1.6a S3, the owner's decision, 2026-12-13: a failure under `-j4` is rerun serially before it is reported; Actions is unchanged), `make repro`, `scripts/static-t2.sh` (it passes only with `STATIC T2: PASS`) and `make iso` with a user-space Limine; every result, with its time and the ISO's SHA-256, goes in the report. Before a docs-only commit, at least `make all` and `make unit`. The user-space Limine: the pinned package of `scripts/install-deps.sh` fetched into a new folder under the builder's home folder, its SHA-256 checked against the pinned value; **a hash mismatch stops** (no other source is tried); only its host tool built, both passed as `make iso LIMINE_DIR=<folder> LIMINE=<folder>/limine`; no sudo, nothing installed outside the home folder. It replaces the routine Kali trial for each code change. **GitHub Actions remains the only evidence: WSL and Kali are never evidence.** Never commit or push from WSL. No Codespace. The Codespace rules below stay for later.
- **The Codespace is the fallback** (for environmental failures on Actions, or on the owner's request): `scripts/remote-regress.ps1` runs the full suite detached on a hash-verified snapshot (about 50 minutes; snapshot with SHA-256 of every file, upload, its own hash-guard proof, `make unit test iso` detached, polling for `MAKE EXIT`, the checks, the final hash comparison, stopping the Codespace). Then confirm the working tree still equals the snapshot. A tool's time limit must never cut a run off silently.
- **The agreed counts:** `tests/expected-checks.txt` holds the number of checks per tag and of unit suites; a full and a sharded run fail on any difference. Every stage that adds or changes checks updates it in the same diff.
- **The Kali trial (never evidence): build and unit tests only** (with `-StaticT2` also the ISO and part static's T2 for the stage's new checks), always run by the owner (the owner's decisions, 2026-11-27 and 2026-11-29). **Since 1.5 S18a (the owner's decision, 2026-12-12) there is no routine Kali trial per code change** (the WSL full pre-check above replaces it). **The module ISO and the disk check after VirtualBox stay required whenever a VirtualBox acceptance runs** (both on Kali, by the owner); one Kali trial per release is optional. Before any Kali step the builder reports its readiness: the commit pushed, the working tree clean, HEAD equal to the commit, the scans done, the host memory and the free space on C: measured. The builder (on the owner's personal laptop) never runs the Kali trial itself and never connects to the work laptop, where the Kali VM is. Two ways:
  - **the normal way:** the owner runs the Kali trial by hand on the work laptop from plain PowerShell with VS Code closed: `git pull --ff-only`, check `git log -1` shows the commit, then `scripts\remote-regress.ps1 -Target Kali -Trial -StaticT2`; the owner returns the result lines or a photo; the builder never connects to that machine; no AI runs there. The script runs on the local Kali VM (key login only; it starts and stops the VM): `make all`, `make unit` and `make repro` (no QEMU boot), `make iso` with its SHA-256 and `scripts/static-t2.sh` (it passes only with `STATIC T2: PASS`), and writes its result into a new folder `build\regression\<run id>\`. Its QEMU timing, stress and kernel-margin results are never evidence (Kali runs other QEMU and gcc versions in a starved VM; VirtualBox runs on the Windows Hypervisor Platform there, see docs/testing.md). Never run it while `MadireOS-Test` runs, and never run the VirtualBox acceptance while the Kali VM runs (both scripts refuse);
  - **the alternative:** the owner fetches the script with `git clone --depth 1 -b wip/<version> https://github.com/mamishimadire/madire-os.git trial-tools` and runs `bash trial-tools/scripts/kali-trial.sh <full SHA>` by hand in the Kali VM's terminal: it creates a new folder, fetches only that commit from the public repository (no token, push disabled), verifies it, builds it with gcc 15 (`make iso` and every unit suite), counts the warnings and `-Werror` lines, installs and deletes nothing, and prints a result block (commit, gcc version, PASS/FAIL, ISO SHA-256, unit suites, warnings); the owner returns the result lines or a photo.
  - The Kali trial's ISO hash is not compared with Actions (different gcc); only Actions' hash counts. Never put a password or credential in a script, a file or the VM.
- **Codespaces is a paid resource: use it efficiently.** Start a Codespace only for a task, stop it as soon as the results are collected, keep extra sessions short, and report the Codespace time with each run.
- Report results by tag (`[0.4]` … and the new milestone's), with the unit suites, `make repro`, the symbol and SSE checks and the protected-file diff.
- **The build must stay reproducible:** `make repro` gives byte-identical `madire.elf` and `madire.kernel`.

## 6. VirtualBox

- **Never change the VM's settings without approval.** Report a difference instead. The only change a test makes is attaching the ISO under test, and (since 1.4) restoring `MadireOS-Test.vdi`'s contents from a pristine copy as the next rule says.
- **`MadireOS-Test`'s disk contents (since 1.4, approved by the owner in 1.4 stage 0):** the disk on SATA port 0 keeps its file, its name and its UUID; only its **contents** change, and only from one of two pristine copies made once by an owner-run step (1.4 stage 13): **"empty"** (the empty disk as it was before 1.4) and **"marked"** (the same disk with Madire's marked test image). Each copy's SHA-256 is recorded when it is made. **The resting state is "empty"** (Madire then boots in Live mode, as before 1.4). An owner-run step that needs the marked disk refuses if any VM is running, checks the pristine copy's SHA-256, copies it over the attached disk file with the VM powered off, checks the attached file's SHA-256 and its UUID (`VBoxManage showmediuminfo`, read only), runs, copies the used disk file into its result folder, then restores "empty" and records its SHA-256 and UUID as the resting disk. `showvminfo --machinereadable` before and after may differ only in the medium lines and `VMStateChangeTime`. No other disk is created, attached or resized for `MadireOS-Test`. **`MadireOS-View` (never evidence) has one disk of its own (the owner's approval, 2026-11-13):** `MadireOS-View-disk.vdi` in `%USERPROFILE%\madire-vm-disks\view\` (UUID `153c9abe-7171-410d-9998-e99d311c8939`), a copy of the pristine "marked" copy given a new UUID (`sethduuid` on the copy), on SATA port 1 (port 0 stays the DVD); no test or script uses it; it is detached, reset or replaced only with the owner's approval; the pristine copies and `MadireOS-Test.vdi` are never registered, opened for writing or attached to it.
- Use `scripts/vbox-acceptance.ps1`; keep its screenshots and serial logs as evidence, and compare the serial logs with QEMU's.
- **Virtual disks only (binding, since 0.12):** the installer and any code that writes to a disk may only ever run against virtual disks (VirtualBox or QEMU disk images), never against the real disks of any host.
- **Host memory for VMs (Kali, `MadireOS-Test`, `MadireOS-View`, scratch VMs; since 1.1; the standing rule since 1.2):** before a VM step, measure the available memory three times; the step runs only if it is steadily at or above the step's threshold. **The builder never closes an app without asking the owner first** (the owner's standing rule, 2026-10-23): if memory is below the threshold, report the three samples and ask; **if no answer has come, that step stops** (it is never run below the threshold). With the owner's answer, the builder may close only the apps the owner named, and only these: Google Chrome (incl. background processes), Microsoft Edge (incl. WebView/background), Grammarly, OneDrive, VoyceMobile. Edge's WebView2 processes (`msedgewebview2.exe`) only when started by `msedge.exe`; never those owned by another app (e.g. Teams, Outlook, Widgets). Close gracefully first (normal close, so Chrome/Edge can restore tabs); force-close only if a process is still running after 30 s. **Never** close Word, Excel, PowerPoint, Outlook, Teams, VS Code, or any other app: the owner closes those. After closing, wait for memory to settle, re-measure (three samples), and list in the report exactly what was closed and the memory before/after. Never reopen apps, change startup settings, or uninstall anything.
- **Owner-run VM steps (since 1.3):** every VirtualBox step is prepared by the builder as a committed script with one stated command line; the owner runs it from plain PowerShell with VS Code closed (the Kali trial the owner runs by hand: normally `scripts\remote-regress.ps1 -Target Kali -Trial -StaticT2` from plain PowerShell, or `scripts/kali-trial.sh` in the Kali VM's terminal; section 5); a fresh builder session judges it from its result folder only. For steps run on the owner's work laptop (since 1.5 S17, plan note (18)(b)), "its result folder" means the paste block the script prints between its BEGIN and END marker lines (also saved in the result folder), which the owner pastes; the result folders, screenshots and serial logs stay on the work laptop. The script measures available host memory three times itself and refuses to start unless all three are at or above the step's threshold (printed); refuses if another named VM is running; never changes a VM's settings (it only attaches the medium under test and, since 1.4, restores the disk contents as the rule above says, and compares `showvminfo --machinereadable` before and after: only the medium and VMStateChangeTime may differ); restores the resting medium and records its SHA-256 and the medium as `showvminfo` reads it; closes no application and asks for no credential; and writes everything (serial logs, screenshots, the memory samples, showvminfo before and after, a summary with its exit status) into one new folder that never overwrites an earlier one. VirtualBox scripts search serial logs for `PANIC` and `FAILED` case-sensitively (`-cmatch`, or `vbox-acceptance.ps1`'s `Absent`), since normal boot lines say "panic_exception" and "panics".
- **`MadireOS-View` gets the latest tested ISO (since 1.3, the owner's standing rule):** after every stage whose full run passes, the builder copies that run's ISO to `%USERPROFILE%\Desktop\madire-view\`, named with the version and the stage (for example `madire-os-v1.3-stage9.iso`), checks its SHA-256, and attaches it to `MadireOS-View` only (`storageattach --storagectl SATA --port 0 --device 0 --type dvddrive`), after checking that no VM is running; it saves `showvminfo --machinereadable` before and after, and only the medium lines (`SATA-0-0`, `SATA-ImageUUID-0-0`) may differ. It never starts a VM and never changes `MadireOS-Test` (whose resting medium stays the latest release ISO). `MadireOS-View` is never evidence.

## 7. Backups, commits and tags

- Back up to a `wip/<version>` branch at every stop point, with a message saying whether the state is TESTED.
- One commit on `main` per milestone, tagged `vX.Y` (or `vX.Y.Z`); delete the `wip` branch after the final push.
- **`wip/` branches are backups only (binding, since 0.10):** never open or merge a pull request from a `wip/` branch into `main`; `main` receives only the single milestone commit, after acceptance. (Branch protection isn't available for this repository, so this rule is the protection.)
- Commit and tag messages are UTF-8 **without a byte order mark**; verify their first bytes (`57 49 50` for "WIP", for example). PowerShell's default output adds a BOM: write message files with `UTF8Encoding($false)`.
- `.vscode/` is never committed.

## 8. Files

- LF line endings, no BOM, no trailing whitespace (follow `.gitattributes`).
- No personal paths in scripts.

## 9. Permissions

- If a command is refused for lack of a permission verdict ("no verdict"), **retry once only**, then stop and report. Never bypass a permission check.

## 10. User memory (binding, since 0.10)

- The kernel reads user memory only through `copy_from_user` (or checks it with `user_readable`), never by dereferencing a user address.
- **Check, then copy:** any milestone that adds memory-unmapping system calls or threads inside a process must make the user-pointer check and the copy atomic (or copy through the physical-access window), with a test that changes the mapping between check and copy.

## 11. Code origin (binding, since 0.12)

1. **Madire OS's own code is written from scratch.** Reference projects (with any licence, or none) may be read for ideas, architecture and design only; their code, text or assets are never copied or closely reproduced. How far each project may be read (READ FULLY, STUDY ONLY, INSPIRATION ONLY) is set in [docs/references.md](docs/references.md); references are studied outside the repository.
2. **Third-party libraries** are allowed only with a permissive licence (MIT, BSD, Apache 2.0, zlib, 0BSD, CC0-1.0; the last two since 0.13), only with the owner's explicit approval per library, kept in `third_party/<name>/` with its licence file, and listed in `THIRD_PARTY_NOTICES` (created with the first library).
3. **Never:** code with no licence; GPL, LGPL or APSL code; snippets from forums, blogs or tutorials. **The only exception is GRUB**, used only as a separate, unmodified build and boot tool, never as Madire code, until 0.13 is tagged (item 5).
4. **Every stage report states "No third-party code added"**, or lists each addition with its licence and approval.
5. **The separate boot tool (since 0.13): Limine** (BSD-2-Clause) replaces GRUB as the only separate-tool exception once 0.13 is tagged; during 0.13 both are used, for the comparison. It is an unmodified release of a pinned version (the binary package), fetched at build time and checked against its pinned SHA-256 on every fetch; only its host tool is built, from the package's own `limine.c`. It is never kept in the repository or built into Madire code, so item 2's `third_party/` and licence-first conditions don't apply to it. Its `LICENSE` and `3RDPARTY.md` go into every ISO and into `THIRD_PARTY_NOTICES` (created in 0.13). Its `3RDPARTY.md` attributes the parts it bundles (among them a decoder of CC-BY-3.0 origin); the one part with an unconfirmed licence (the cursor code in its `vga_textmode.c`) is a known item, recorded in `THIRD_PARTY_NOTICES` and [docs/evaluations/limine.md](docs/evaluations/limine.md).
6. **Asset origin:** assets (images, fonts, sounds and the like) are by default only original work, CC0, public domain, CC-BY or SIL OFL; CC BY-SA only with the owner's approval; never assets with no licence or of unknown origin. `THIRD_PARTY_ASSETS.md` is created when the first third-party asset ships.

**Licence decided: Apache 2.0 + trademark note; contributions via DCO.** See [LICENSE](LICENSE), [NOTICE](NOTICE), [TRADEMARKS.md](TRADEMARKS.md) and [CONTRIBUTING.md](CONTRIBUTING.md).

## 12. Build and test commands

```powershell
powershell -ExecutionPolicy Bypass -File scripts\actions-regress.ps1 -Dispatch     # Windows: the official regression on GitHub Actions (sharded)
powershell -ExecutionPolicy Bypass -File scripts\actions-regress.ps1 -Collect <run id>   # download a finished run into build\regression\<run id>\
powershell -ExecutionPolicy Bypass -File scripts\remote-regress.ps1        # Windows: the fallback, the full regression in the Codespace (starts and stops it) (not used for now)
powershell -ExecutionPolicy Bypass -File scripts\remote-regress.ps1 -Target Kali -Trial -StaticT2   # the owner's Kali trial, by hand on the work laptop (starts and stops the Kali VM; never evidence; optional, once per release)
powershell -ExecutionPolicy Bypass -File scripts\build.ps1                 # Windows: build and test in the Codespace, fetch the ISO (not used for now)
powershell -ExecutionPolicy Bypass -File scripts\vbox-acceptance.ps1       # Windows: VirtualBox acceptance test
```

```sh
make            # kernel
make iso        # bootable ISO (also runs scripts/check-bootscreen.sh)
make unit       # host unit tests
make repro      # reproducible-build check
make test       # unit tests + repro + QEMU tests (run detached, see section 5)
make test-shard SHARD=<part>   # one part of the QEMU tests (static, 1-10, final)
make iso LIMINE_DIR=<folder> LIMINE=<folder>/limine   # the WSL full pre-check's ISO with the user-space Limine (section 5)
bash scripts/static-t2.sh <source folder>             # part static's T2 (passes only with STATIC T2: PASS)
git clone --depth 1 -b wip/<version> https://github.com/mamishimadire/madire-os.git trial-tools   # the owner, in the Kali VM: fetch the trial script
bash trial-tools/scripts/kali-trial.sh <full SHA>   # the owner's Kali trial, by hand in the Kali VM (build + unit tests, never evidence)
```

## 13. Quality rules (since 1.5 S18a, the owner's decisions)

- **The testing discipline T1-T4** (the owner, 2026-11-19; applied since 1.5 S9):
  - **T1:** when a test helper, target or step changes, every check that uses it is listed and each check's conditions (not only its steps) are rechecked; the list is reported.
  - **T2:** every new or changed check's pass condition is proven both ways before the commit: against a passing log (or the model's output) it passes, against a deliberately broken one it fails, and it fails when its anchor line is missing; the results are reported.
  - **T3:** every new test step or command is checked through the real router or entry point, not only the model.
  - **T4:** unit tests whose literal counts or totals the code changes (for example the icon point totals) are checked by hand.
- **Realistic states:** every new or changed behaviour of the desktop or Files is checked with no window open and with a window focused, and in any other state a user meets it in (the owner, 2026-12-12).
- **A mutation check for every new guard:** the guard is removed in a WSL build and its test is shown to fail; the result is reported (the owner, 2026-12-12).
- **A fresh-eyes review before each stage's final commit:** a separate session or agent that did not write the code reads the stage's whole diff (read only, as section 1's reviewer); its findings are reported with their severity and either fixed or given a backlog row; **a data-safety finding (anything that can lose or damage the user's files or data) stops the stage** until the owner decides (the owner, 2026-12-12).
- **An owner try-list at every TESTED:** the report that marks a stage TESTED gives the owner a short list of things to try by hand on the tested ISO, each with what should happen (the owner, 2026-12-12).
- **"Known limitations" in every release's notes:** every release's notes have a "Known limitations" list (every known limitation, open LOW finding and deferred item that affects users); nothing known ships silently (the owner, 2026-12-12).
- **Editing files:** new C files are written whole; existing files change only by exact replacements (never by a shell heredoc or a script holding backslash escapes, which can turn `\n` or `\0` into real bytes); C diffs are scanned for non-ASCII bytes and odd quotes before the commit.
- **Names:** every new file-level static gets the file's prefix, and a name-clash scan (the new names searched for across the whole tree) is reported before the commit.
- **Pre-commit scans:** no `??` in any string literal (gcc 15's `-Werror=trigraphs`); a unit case for every new kernel hook, proving each new callback or environment field is connected as the kernel connects it, not only modelled.
- **Reports** say whether `docs/backlog.md` changed.
