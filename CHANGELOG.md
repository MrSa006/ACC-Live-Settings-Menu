# Changelog

## 2.0.0 — release candidate
- Added verified live application of all 26 supported ACC 2.4.9 settings.
- Added binary and settings-region validation; unsupported binaries use INI-only mode.
- Added transactional writes with readback, rollback and conflict handling.
- Kept persistent INI saving separate from live settings.
- Added an optional auto-apply mode and safeguards for dialogue/load transitions.
- Added portable tests and an offline binary-map verifier.

## 1.0.0
- Initial F1 menu companion with INI editing, validation and backup.
- INI changes required restarting Skyrim.
