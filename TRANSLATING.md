# Translating ACC Menu Companion

The mod reads flat UTF-8 JSON files in:
`Data/SKSE/Plugins/ACCMenu/Languages/`.

1. Copy English.json to a new file with a distinct ASCII filename, e.g. Polish.json.
2. Change the value of "_language_name" to the language's display name.
3. Translate the values only. Keep the original English keys unchanged, including spaces and punctuation.
4. Save as UTF-8 JSON. Do not change the companion DLL or the original ACC INI.
5. Restart Skyrim to discover new files, then select your language from the menu.

Missing, empty or invalid translations fall back to the original English text.
Malformed JSON catalogs are skipped, and unknown language preferences fall back
to English. Use a JSON editor to validate the file. Rare technical errors
can remain English, and the navigation section names are intentionally fixed.
Logs, INI setting keys, camera parameters and live memory verification are unchanged.

If glyphs are unavailable in the installed SKSE Menu Framework font, use a
supported font or pick another language. The language selector keeps ASCII
language identifiers visible as a recovery aid. To reset the preference with
Skyrim closed, set Language=English in Data/SKSE/Plugins/ACCMenu.ini or remove
that preference file. Do not delete AlternateConversationCamera.ini.

The included translations are a first pass and community corrections are welcome.
