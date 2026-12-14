# Base Tier Tooltip

An independently versioned RuffnecKk D2RLoader plugin. It shows whether a weapon or armor base item is Normal, Exceptional, or Elite.

## Status

Version 0.1.0 builds against D2RLoader PluginSDK 0.5.0 (ABI 5).

The plugin edits the item tooltip body through `registerItemTooltipEditListener`, reads the displayed or compared item through `ItemService::getItemInfo`, and resolves `ItemInfo.code` against a base-tier table generated from the game's own `weapons.txt` and `armor.txt`.

It does not use native hooks, hard-coded RVAs, direct game-memory access, or item mutation.

## Base tier data

The generated header is `src/items/generated/base_tier_map.generated.hpp`, 523 codes. It is produced from the D2RLoader table compiler cache, which is a read-only view of the installed game:

```text
<game>\d2rloader\data\compiler\<gameVersion>\data\global\excel\{weapons,armor}.txt
```

The header records the game version and the SHA-256 of both tables. Regenerate after a game or mod update:

```powershell
python tools/base-tier/generate_base_tier_map.py
python tools/base-tier/generate_base_tier_map.py --check   # 生成物是否过期
```

Rules: `normcode` is Normal, `ubercode` is Exceptional, `ultracode` is Elite. A row's own `code` takes the tier of whichever tier column references it; a code that no tier column references is Normal, which covers standalone bases and quest items such as Khalim's Flail. A code claimed by two different tiers aborts generation with a non-zero exit instead of guessing.

## Configuration

`config/ruffneckk-base-tier-tooltip.toml`:

| Key | Default | Meaning |
| --- | --- | --- |
| `[base_tier_tooltip] enabled` | `true` | Master switch. When false, no listener is registered. |
| `[display] display_mode` | `"separate_line"` | `separate_line` inserts its own line directly under the item name; `name_suffix` appends `[Exceptional]` to the item name line instead. |
| `[display] style` | `"full"` | `full` prints `底材级别：扩展级`; `short` prints `Exceptional`. Applies to `separate_line` only; `name_suffix` always uses the short label. |
| `[display] language` | `"auto"` | `auto` follows the client UI language. Or pin one of `enUS`, `zhTW`, `zhCN`, `deDE`, `esES`, `frFR`, `itIT`, `koKR`, `plPL`, `jaJP`, `ptBR`, `ruRU`. |
| `[display] show_normal` | `true` | Show the Normal tier. |
| `[display] show_exceptional` | `true` | Show the Exceptional tier. |
| `[display] show_elite` | `true` | Show the Elite tier. |
| `[display] show_on_ground` | `false` | Also tag item names lying on the ground. Ground labels always use the short label and keep the item's own color. |
| `[diagnostics] enabled` | `false` | Logs code, resolved tier, quality, container, item level, and class ID for the first 12 hovered items. |

Unknown keys, unknown tables, and malformed values are rejected; the plugin then keeps its built-in defaults and logs a warning that names the offending line.

## Display modes

Both modes run through `registerItemTooltipEditListener` on `ItemTooltipEditPart::Body`.

That is not a preference. `registerItemTooltipListener` documents itself as adding text "to a displayed item tooltip", while the edit listener "runs on the UI thread for the displayed item and the item in its equipped comparison". A separate line drawn with the addition listener therefore never appeared in the equipped comparison window, which is why both modes moved to the body edit.

`Body` is delivered in native storage order while the game renders body lines from bottom to top, so the item name is the **last** stored line. The name line is recognised by content: the last line must not be blank and must not be a stat line (a key/value pair separated by `:` or a full-width `：`). Trailing ASCII spaces are trimmed before editing, and color markers (`0xFF c x` written as UTF-8 `ÿc x`, or `U+FFFD` in some mods) are preserved in place.

`separate_line` inserts the tier line immediately before the stored name line, which renders it directly under the name and above the damage or defense line. Insertion is skipped when the body already contains the same line, so a second pass cannot duplicate it.

`name_suffix` appends ` [<short tier>]` to the name line, so the result reads `Gladius (36) [Exceptional]`.

## Fallback placement

Loaders without the ABI 5 edit listener cannot use either mode. In that case the plugin registers two `registerItemTooltipListener` listeners with `AboveAnchor` and the separate-line text:

| Anchor | Items it covers |
| --- | --- |
| `Damage` | Weapons. The tier line sits directly above the one-hand or two-hand damage line. |
| `Defense` | Armor and shields. The tier line sits directly above the defense line. |

Each uses `fallback = Omit`, so the anchor that does not apply to the hovered item contributes nothing. Region edges are not used: D2R assembles the tooltip from separate slots, and `Attributes` + `Top` lands between the attack-speed line and the socket line rather than under the item name.

The fallback covers the displayed item only; the equipped comparison window has no tier line, and the plugin logs that limitation at load.

## UI language

The plugin never reads game memory or guesses a locale. It asks `LocalizationService` for the game's own `d2r:ItemStats1h` text (the item defense line, for example `Defense: %d`) and matches the result against the twelve translations D2R ships. Only an exact match selects a language; a key echo, an empty string, or an unknown translation leaves the previously detected language untouched.

D2RLoader publishes the localization service before the language tables are populated, so the load callback usually cannot detect the language yet. The plugin retries on the first tooltip and logs one line when detection succeeds.

## Ground labels

`show_on_ground = true` registers `GroundItemLabelListener` and appends ` [<short tier>]` to the label of items lying on the ground. The plugin never changes `palette`, so each item keeps its own quality color, and it leaves labels untouched when another plugin already wrote a replacement.

D2RLoader caps the replacement buffer at 124 bytes including the terminator. A label that would exceed it is left unchanged rather than truncated, so long item names silently keep their original text.

## Diagnostics

`[diagnostics] enabled = true` logs the first 12 hovered or ground items, then stops:

```text
diagnostics: code=9ss tier=Exceptional quality=superior container=inventory ilvl=36 classId=...
```

This is the fastest way to report a wrong or missing tier: the line carries the exact base code, the tier the plugin resolved, and the container and quality the game reported.

## Verification

| Test | Covers |
| --- | --- |
| `ruffneckk.base-tier-tooltip.smoke` | Exported entry points, ABI 5 manifest resource, embedded config equals the shipped TOML. |
| `ruffneckk.base-tier-tooltip.mapping` | Code-to-tier lookup for `ssd`/`9ss`/`7ss`/`qui`/`xtp`/`uui`/`fla`/`qf1`, unknown codes, configuration parsing including rejected input, the shipped TOML, every language fingerprint, the twelve-language text table, tooltip text selection, name-suffix insertion, separate-line insertion, and the ground-label length boundary. |

Neither test loads D2R. Both run in CTest.

## Roadmap

| Phase | Scope |
| --- | --- |
| P0 | SDK 0.5.0 vendoring, CMake target, policy registration. |
| P1 | Item-tooltip listener. |
| P2 | Generated base-tier map, item-code resolution, configuration-driven text. |
| P3 | UI language detection through `d2r:ItemStats1h` and a twelve-language text table. |
| P4 | Inline name suffix through `ItemTooltipEditPart::Body`. |
| P5 | Separate line moved to the body edit so the equipped comparison window also shows it. |
| P6 | Ground-item labels through `GroundItemLabelListener`, off by default. |
| P7 | Release: changelog, version, packaged artifact. |