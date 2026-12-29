# Changelog

## 2.1.0 — localization (source test candidate)
- Added UTF-8 JSON language catalogs: English, Turkish, German, French, Spanish, Brazilian Portuguese, Russian, Simplified Chinese.
- Added a language selector, saved separately in ACCMenu.ini, with English fallback for missing or malformed translations.
- Localized all 26 setting labels, menu controls, common status messages and help text; diagnostic details and navigation identifiers remain English.
- Added portable locale parser, discovery, persistence and coverage tests. The original 2.0.1 live mapping and INI save code are unchanged.
- Windows/game/font verification required before a public release.

## 2.0.1 — release candidate
- Preserve the deployed INI file identity/hardlinks by writing through its existing handle instead of replacing the file.
- Stage and verify a separate backup before any write. Attempt same-handle rollback on save failures.
- Refuse creation of missing INIs; show backup/deployment recovery guidance.
- Clamp numeric editing to the existing validation bounds and clarify zoom direction.
- Preserve the verified 2.4.9 live settings mapping and camera logic.
- Add hardlink preservation, independent backup, failure and rollback regression tests.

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
