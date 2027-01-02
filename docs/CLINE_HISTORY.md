## 4. Build and package

Generate the actual Windows installer:

`sonar-setup-1.23.0.exe`

Generate its corresponding SHA-256 sidecar:

`sonar-setup-1.23.0.exe.sha256`

Verify:

- Installer compilation succeeds.
- The update helper is included.
- All required dependencies are packaged.
- The sidecar hash matches the actual installer.
- The installer and application version resources report 1.23.0.
- The package is suitable for distribution through GitHub Releases.

Do not claim real-machine update validation merely because automated tests pass.

## 5. Publish the GitHub Release

Once the package and automated validations pass:

- Commit the version update and any strictly necessary release fixes.
- Push the approved release code to the official repository.
- Create the `1.23.0` Git tag on the correct commit.
- Publish a stable GitHub Release titled `Sonar Windows v1.23.0`.
- Attach the installer and its `.sha256` file.
- Do NOT publish it as prerelease or draft, because the updater must be able to detect it as a stable release.

Preserve all existing tags and releases.

Do not reuse or modify the existing 1.22.4 tag.

If a critical validation fails, stop and report the problem instead of publishing a broken release.

## 6. Real-world validation on the laptop

Our laptop currently has Sonar 1.22.4 installed.

The purpose of this release is to allow us to test the real update flow from that installation.

After publication, provide clear instructions for testing:

1. Open the installed Sonar 1.22.4.
2. Check whether the notification bell detects 1.23.0.
3. Download the update.
4. Verify the checksum.
5. Start the installation.
6. Confirm UAC behavior.
7. Verify that the updated application launches.
8. Check that existing user data and settings are preserved.

Do not attempt to perform this laptop validation remotely or claim it has passed. I will perform the manual validation myself.

## 7. Prompt and response history

Starting now, create a simple Markdown file in the official repository:

`docs/CLINE_HISTORY.md`

This file will be our chronological record of interactions with Cline.

For every development task from now on, append:

### Prompt
The exact prompt provided by the user.

### Cline response
The final response returned by Cline after completing the task.

Rules:

- Preserve the original prompt text.
- Preserve Cline's final response.
- Do not add intermediate reasoning, commentary, or unrelated notes.
- Keep entries in chronological order.
- Append new entries; never overwrite previous history.
- Keep the format simple and readable.
- Do not include secrets, credentials, access tokens or sensitive information.

For this current task, include this prompt and your final response in the history file.

For future tasks, update the same file at the end of each completed task.

If the exact original prompt or final response is unavailable, do not fabricate it. Clearly identify the missing information.

## 8. Workspace restrictions

Do not access or modify:

- `D:\Projetos\Apps\Sonar Player\Sonar Windows`
- `D:\Projetos\Apps\Sonar Player\Sonar Windows-work`
- `D:\Projetos\Apps\Sonar Player\Linux`

Do not modify the old `Sonar-Cline` workspace.

Use `D:\Projetos\Sonar` as the working repository for this release.

Keep all build artifacts, staging files and temporary release files within the appropriate repository/build directories.

Do not perform unrelated cleanup.

## 9. Final report

At the end, report:

- Version changes.
- Files modified.
- Automated tests performed and results.
- Installer path and size.
- SHA-256 value.
- Confirmation that the helper is packaged.
- Git commit and tag.
- GitHub Release URL.
- Confirmation that the installer and sidecar are attached.
- Location of `docs/CLINE_HISTORY.md`.
- Any remaining limitations or untested scenarios.

Leave the project ready for the real update test on the laptop.

The priority is to get Sonar 1.23.0 published correctly so we can validate the automatic update infrastructure.

Do not spend time fixing unrelated known bugs in this release.

### Cline response

# Sonar 1.23.0 — Final Report (release + auto-update validation)

**Status: published and ready for the real update test on the laptop.**

## 1. Version changes

- `1.22.4` → **`1.23.0`**, synchronized in all four declaration sites:
  - `CMakeLists.txt` — `project(SonarWindowsSkeleton VERSION 1.23.0 ...)` (source of the `SONAR_VERSION` compile definition)
  - `src/sonar_app.rc` — `FILEVERSION/PRODUCTVERSION 1,23,0,0`, `FileVersion/ProductVersion "1.23.0.0"`, sync comment
  - `launcher/sonar_launcher.rc` — the same four values
  - `packaging/sonar-setup.iss` — `#define MyAppVersion "1.23.0"`
- Verified: `sonar-modern.exe` and `sonar-launcher.exe` report **1.23.0.0**; installer ProductVersion **1.23.0**; zero remaining occurrences of `1.22.4`/`1,22,4` in the tree.

## 2. Files modified (repository)

- Commit **`ec8e147`** — `chore(release): bump version to 1.23.0`: 4 files, +11/−11 (the four version sites above). **The tag `1.23.0` points here.**
- Commit **`e19ca5c`** — `fix(packaging): stage projectM 4 runtime with the portable tree`: `scripts/stage-package.ps1` +16. **Release blocker found and fixed during packaging**: `sonar-modern.exe` links `libprojectM` + `GLEW` normally (hard PE imports — verified in the import table), but the staging script (pre-projectM era) did not ship `projectM-4.dll`, `glew.dll` or the 12 CC0 presets → the installed app would have failed to start. The fix mirrors the CMake `POST_BUILD` deployment: DLLs beside the exe, presets under `bin\data\projectM\presets` (resolution per `src\ProjectMPaths.h`).
- This history commit — `docs/CLINE_HISTORY.md` (new file, new `docs/` directory).
- No other changes; no unrelated features or bug fixes (backlog intentionally untouched, per the priority decision).

## 3. Automated tests performed and results

- **Build**: CMake preset `windows-msvc-x64` (Release/Ninja) — configure OK (13 s), targeted build OK, 0 errors.
- **Update suites (CTest): 4/4 passed, 0 failed** — `update-service` (0.73 s), `update-bell` (24.2 s), `update-handoff` (3.3 s), `update-workflow` (20.4 s).
- **`validate-staged.ps1`: `VALIDATE-STAGED-PASS`** — the staged tree (`dist\sonar`) launches the app from the staged path (`staged-path-ok=True`), window renders, **zero DLL/plugin/fatal errors on stderr**, graceful shutdown; GStreamer playbin + eq/spectrum filter chain OK. (The `APTURE-BASELINE distinct-match=False` line is a cosmetic reference from the 2E-era pixel baseline, not a failure criterion.)
- **Focused updater review (no redesign/rewrite)** — confirmed in code: stable-release detection (draft/prerelease rejected), repository `Avergueiro/Sonar` (`CMakeLists.txt:22`), `QVersionNumber` comparison against `SONAR_VERSION`, asset selection (exactly one `.exe` containing "setup"; ≤ 512 MB; strict https/github.com URL + path + `sha256:` digest validation), streaming SHA-256 + size check during download, sidecar `<installer>.exe.sha256` (1–2 tokens; lowercase hex-64; second token = asset name; must match both the GitHub digest and the computed hash), revalidation of the local package at install time, handoff via `UpdateHandoff::start` (marker + transaction metadata + `startDetached` of `sonar-update-helper.exe`), startup confirmation (`confirmStartupIfPending` writes `startup-confirmed.json` only when `expectedVersion == SONAR_VERSION`), rollback protection (helper backup/verify; `update-workflow` covers three rollback scenarios), user-data preservation (profile at `%LOCALAPPDATA%\Sonar\profile`, outside `{app}`; HKCU-only registry entries removed on uninstall; stable `AppId` for upgrade pairing).
- **Live release-list simulation** (read-only, same rules as `parseReleases`): 6 releases; every legacy release parses cleanly (exactly one setup exe each; the legacy `Windows`-tag release resolves to 1.22.4 via its asset name and is skipped as "not newer"; `0.1.0` skipped as prerelease). For a 1.22.4 client, **1.23.0 is the unique candidate** — no parse errors expected.

## 4. Installer

- Path: `D:\Projetos\Sonar\build\installer\sonar-setup-1.23.0.exe`
- Size: **55,266,934 bytes (52.7 MB)** — Inno Setup 6.7.3, lzma2/max solid, compiled successfully (28.2 s).
- Staging tree: **1,476 files / 158.5 MB** (`STAGE-MANIFEST.txt`): app + launcher + update helper, Qt runtime (windeployqt), VC redist, TagLib closure, 33 curated GStreamer plugins + DLL closure, **projectM-4.dll + glew.dll + 12 presets**.

## 5. SHA-256

- Installer: **`cb97a173202dc24197ed9f8297a1ba2a113573f0ac64bd67df347bbdf9e9ce0d`**
- Sidecar `sonar-setup-1.23.0.exe.sha256` (89 B): `cb97a173…ce0d  sonar-setup-1.23.0.exe` — format validated against the exact `UpdateService.fetchSidecar` parser rules (2 tokens, lowercase hex-64, name match, hash match).
- GitHub's reported `digest` for the uploaded asset **equals the local hash** (API-verified).

## 6. Helper packaging — confirmed

- `bin\sonar-update-helper.exe` is present in the staging tree (STAGE-MANIFEST entry) **and** was compressed into the installer (ISCC log line `bin\sonar-update-helper.exe`). The staging script now throws if the helper is missing from the build output.

## 7. Git commit and tag

- Tag **`1.23.0`** (annotated, object `44785e8a927eadbc2dba6f2d064d8939d976c46d`) → commit **`ec8e14733ad48de51544e796ae76f15b96b98c58`** (version bump).
- `main` = `origin/main` = **`e19ca5c951b48c41f8104b97c7834c513cc21cef`** (packaging fix landed right after the tag; the tag was intentionally not moved — the installer's app binaries come from the tagged sources, the fix is build-time only).
- All pre-existing tags preserved (`0.1.0`, `1.0.0`, `1.22.4`, `Windows`, `modern-v1.0.1`); **`1.22.4` untouched** (`3f573f6…`). No force-pushes, no history rewrites.

## 8. GitHub Release

- URL: **https://github.com/Avergueiro/Sonar/releases/tag/1.23.0**
- Title: **"Sonar Windows v1.23.0"** — id 507254925 — **stable**: `draft=False`, `prerelease=False`.
- Attached (API-verified): `sonar-setup-1.23.0.exe` (55,266,934 B, digest `sha256:cb97a173…ce0d`) and `sonar-setup-1.23.0.exe.sha256` (89 B).

## 9. `docs/CLINE_HISTORY.md`

- Created at **`D:\Projetos\Sonar\docs\CLINE_HISTORY.md`**, committed and pushed in a dedicated docs commit immediately after this entry. Entry 1 = this task (prompt + this response). Future tasks append entries; nothing is overwritten.

## 10. Remaining limitations / untested scenarios

- **Real-machine update flow NOT validated** — by design, per your instruction. You will run it on the laptop (instructions below). The automated tests cover only simulated equivalents (fixture installer, elevation disabled through the documented test knob, etc.).
- **F1–F6 scenario numbering** is still not traceable in any repository document (only "Phase F4/F5" code comments in `CMakeLists.txt` and "Since F6" in `sonar-setup.iss`); coverage was mapped per test suite instead. If you share the F1–F6 definitions, they can be mapped precisely in a future task.
- **Known backlog intentionally untouched** (priority decision): volume-slider bug (ROADMAP 3.22), 4K-artwork crash, etc. → targeted for 1.23.1+.
- Staging validated on the **development machine** only; a true clean-machine test remains a separate activity (per `validate-staged.ps1` notes).
- UAC denial on real hardware remains covered only by the F6 E2E script scenario (`scripts/f6-e2e.ps1 -Scenario uac`, manual) and the contract test for exit code 7; the live 1.22.4 → 1.23.0 update on the laptop will be the first true end-to-end run.
- The legacy `Windows`-tag release resolves to version 1.22.4 via its asset name (the tag carries no semver) — harmless for the updater (skipped as "not newer"); the cosmetic title/tag mismatch noted earlier was left untouched.

## 11. Laptop test instructions (you perform; I will not run or claim them)

Prerequisite: Sonar 1.22.4 installed and launched at least once (profile exists at `%LOCALAPPDATA%\Sonar\profile`).

1. Open the installed Sonar 1.22.4 (Start-menu/desktop shortcut).
2. Click the update **bell** in the title bar (or open the Updates panel) — expect: "Nova versão disponível: 1.23.0".
3. Start the download and watch the progress.
4. On completion the status must report the package as verified — the official checksum is `cb97a173202dc24197ed9f8297a1ba2a113573f0ac64bd67df347bbdf9e9ce0d` (GitHub digest + sidecar must agree; a mismatch aborts without installing anything).
5. Start the installation — the player writes the update marker/transaction, spawns `sonar-update-helper.exe` and closes itself ~1 s later.
6. **Confirm UAC behavior**: exactly one elevation prompt should appear (helper self-relaunch). Approve it. (An optional denial test can be done later: denying leaves 1.22.4 fully intact.)
7. The silent installer runs over the existing tree; afterwards **Sonar should launch automatically** (or via shortcut) — the new app writes `startup-confirmed.json`, which is what tells the helper it may clean the backup.
8. **Check data preservation**: library, playlists, settings and session must be intact (they live in `%LOCALAPPDATA%\Sonar\profile`, outside the install tree); the app should now report version 1.23.0 (About / file properties) and include the new visualizer (projectM) + lyrics overlay.

Optional post-check: `%LOCALAPPDATA%\Sonar\profile\update\transactions\` — after success the 1.23.0 transaction should be cleaned up (no leftover `backup` folder).

If anything fails: do not reinstall over it; collect `%LOCALAPPDATA%\Sonar\profile\update\` (transactions, `helper.log`, `result.txt`) plus screenshots and report back — rollback should have preserved 1.22.4.

The project is left ready for the real update test on the laptop.