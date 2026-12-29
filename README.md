# Alternate Conversation Camera - Live Settings Menu

**ACC Menu Companion 2.1.0 (localization test candidate)** | Skyrim AE 1.7.104.0 | ACC 2.4.9

An unofficial, standalone SKSE companion plugin by MrSa. Configure Alternate
Conversation Camera in-game through SKSE Menu Framework 3 instead of manually
editing its INI file and restarting Skyrim.

This project requires the original Alternate Conversation Camera mod. It does
not distribute or replace the original camera DLL, INI, or original source code.

## Features

- 26 camera, offset, zoom, dialogue interface and letterbox settings.
- Live application to the current game session with no restart required on the
  verified ACC build. Changes take effect for subsequent conversations.
- Separate persistent INI saving, verified independent backup and preservation
  of comments and unrelated settings.
- In-place INI updates keep existing file identity and hardlinks intact (for
  example, Vortex hardlink deployment). No active INI replacement or deletion.
- Numeric editor range clamping with clear zoom direction hints.
- Optional automatic application of edited fields.
- No ESP, Papyrus scripts, or replacement of the original ACC DLL.
- Strict binary validation and a fail-safe INI-only mode for unknown ACC builds.

## Requirements

- Skyrim AE 1.7.104.0 (Steam) and matching SKSE 2.3.1.
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444).
- [Alternate Conversation Camera](https://www.nexusmods.com/skyrimspecialedition/mods/21220), version 2.4.9.
- [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352), version 3.

Live application supports only the verified ACC 2.4.9 binary:

- File size: 288,256 bytes
- SHA-256: `0992a6f57ff47ecdb2d815d0997a05059d6814e9b0f1bd8a755de07d93cef54e`

A different ACC binary, even if it has the same version number, is not
automatically supported. The plugin checks the disk image, the loaded module,
the relevant instruction signature and the writable settings regions before
allowing live writes. Unsupported binaries retain INI editing only; restart
Skyrim to load saved changes. The companion itself targets runtime 1.7.104.0.

## Installation and use

1. Install the original ACC and all requirements first.
2. Build this project (see below) or install a compatible compiled release.
   The generated mod archive contains `SKSE/Plugins/ACCMenu.dll` and, if built,
   its optional PDB, the license and release notes. Do not install this source archive as a mod.
3. Load a game, then open the SKSE Menu Framework menu (F1 by default).
4. Open **Alternate Conversation Camera** and change the desired settings.
5. Select **Apply live (no restart)** while not in dialogue. Close the menu
   to allow the queued task to execute, then initiate a new conversation.
6. Select **Save INI** to persist the changes to disk. Live application and INI
   saving are separate operations. Lower zoom values give a closer view; higher
   values give a wider view (editor range 1–179).
7. Optionally enable **Auto apply field changes** after verifying manual live
   application.

Live changes are deliberately refused while an active dialogue or loading
transition is in progress. The original INI is backed up to
`AlternateConversationCamera.ini.accmenu.bak` on save. Keep your own backup as
well, especially when using a mod manager that may redeploy INI files.

### Upgrading from 2.0.0

The old save method replaced the deployed INI with a temporary file. That
can break a mod manager's hardlink; subsequent deployments may discard the
detached file. A missing INI was observed during Vortex testing. The exact
sequence that removed it has not been reproduced.

2.0.1 opens the existing INI with write/delete sharing denied, verifies an
independent backup, updates bytes through the existing file handle, flushes,
reads back, and attempts rollback if any write/verify operation fails.
This is an in-place update, not a crash-atomic transaction: a sudden process
or power failure may require restoring the verified backup. The plugin never
automatically replaces or recreates a missing deployed INI.

If your INI went missing in 2.0.0, keep a copy of its .accmenu.bak outside the
mod directories, restore/reinstall the original ACC INI through your mod
manager, and deploy again before using Save INI. Back up your settings first.
For a hardlink deployment, confirming the deployed and staging INI are still
linked is a useful test. Verify the settings after restarting and redeploying.

## Build from source

Build on Windows using MSVC (C++23), xmake 3.x, a 1.7.104-compatible
CommonLibSSE-NG checkout, and the SKSE Menu Framework 3 API headers.
These external dependencies are **not** bundled in this repository.

Use the existing local SKSE toolchain layout (a sibling `_toolchain` folder),
or configure the paths explicitly in PowerShell:

```powershell
$env:ACC_COMMONLIB_ROOT = "C:\path\to\CommonLibSSE-NG-for-1.7.104"
$env:ACC_MENU_API_ROOT = "C:\path\to\SKSE-Menu-Framework-3-API"
.\Build-1.7.104.bat
```

The build script stages the matching DLL archive in `dist/`. See
[Turkish build and technical notes](README-TR.md) for additional details.
A generic upstream CommonLib version is not guaranteed to support this runtime;
use the matching 1.7.104 toolchain. Third-party components remain subject to
their respective licenses.

## Validation and limitations

The supplied ACC 2.4.9 binary was verified offline against all 26 setting
locations using `tools/verify_acc249.py`. Portable C++ tests cover INI parsing
and preservation, setting validation, live value encoding, transactional
rollback and conflict refusal. A mock API integration test covers the menu
and task flow, including in-place hardlink preservation on a real temporary
filesystem, independent backups, missing-file handling, failure injection and
rollback. The user confirmed live first/third-person switching, zoom and
letterbox toggle in 2.0.0. These tests do not establish Windows/Vortex behavior
for the new save path. 2.0.1 still needs a Windows build and in-game
save/restart/redeploy verification before a stable release.

The companion updates only verified writable settings data in the original
plugin's loaded image, never its executable code or DLL file. It does not
install a new game hook or trampoline. Do not use other live ACC editors at
the same time. Back up your INI before testing; report issues with
`Documents/My Games/Skyrim Special Edition/SKSE/ACCMenu.log` and your ACC version.

## Credits

- **NasiGorengCumi / NasiRawon** and the original ACC contributors — [original
  mod](https://www.nexusmods.com/skyrimspecialedition/mods/21220).
- **QTR-Modding** — [SKSE Menu Framework 3](https://github.com/QTR-Modding/SKSE-Menu-Framework-3).
- **CommonLibSSE-NG contributors** — [CommonLibSSE-NG](https://ng.commonlib.dev/).
- **SKSE team** — [Skyrim Script Extender](https://skse.silverlock.org/).
- **MrSa** — companion project and testing, developed with AI coding assistance.

This is an unofficial add-on, not an official ACC release.

## License

The companion project is GPL-3.0 (see [LICENSE](LICENSE)). The upstream dependencies retain their own license and notice requirements. [Source repository](https://github.com/MrSa006/ACC-Live-Settings-Menu).

## Language support (2.1.0)

Eight UTF-8 JSON catalogs are included. Choose a language at the top of the
settings page. The selected language is saved to the companion's own
`SKSE/Plugins/ACCMenu.ini`; it does not change AlternateConversationCamera.ini.
If the menu framework lacks combo exports, the language button cycles through
the installed languages. The fixed navigation names remain English to keep
menu registration paths stable. Technical diagnostic details may also remain
English so logs and troubleshooting retain their original wording.

See `TRANSLATING.md` for custom languages. Windows compilation, in-game
behavior, translations and font coverage (especially Cyrillic and CJK)
still require testing. No new game executable revision is supported.
