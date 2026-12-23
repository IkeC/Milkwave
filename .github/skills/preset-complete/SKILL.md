---
name: preset-complete
description: 'Mark Milkwave preset tracker entries complete. With no argument, complete every in-progress preset; with a preset title, Shadertoy ID, or URL, complete that specific entry.'
argument-hint: '[preset title, Shadertoy ID, or URL]'
---

# Complete preset tracker entries

Updates the source-of-truth tracker at
[../preset-convert/references/presets.md](../preset-convert/references/presets.md). A completion
records the user's confirmation that the preset is accepted.

## Procedure

1. Read the tracker and use today's local date in `YYYY-MM-DD` format.
2. If invoked **without an argument**, find every row whose status is exactly `in progress` and
   change its status to `complete` and its date to today's date. If none are found, report that
   there was nothing to update.
3. If invoked **with an argument**, resolve it to exactly one tracker row by matching the full
   `Preset` value, the Shadertoy ID, or the ID in a Shadertoy `/view/<ID>` URL. If there is no
   match, report that and do not edit the tracker. If multiple rows match, ask the user to identify
   the intended entry. For one match, set its status to `complete` and update its date, regardless
   of its previous status. If it is already `complete`, leave it unchanged.
4. Change only the selected row's `Status` and `Date` cells. Preserve its notes, source link, and
   position in the table; do not modify any other statuses.
5. Re-read the changed rows and verify each selected entry has status `complete` and today's date.
   Report which presets were updated.

## Boundaries

- With no argument, update only rows currently marked `in progress`; do not change candidates,
  skipped entries, or previously converted entries.
- Never add or remove tracker rows as part of completion.
- Do not infer completion from a successful conversion; this skill represents the user's explicit
  acceptance.
