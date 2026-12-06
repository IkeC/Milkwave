---
name: preset-candidate
description: 'Add a Shadertoy shader to the Milkwave preset candidate tracker without converting it. Use when a user provides a Shadertoy URL and asks to add, track, or nominate it as a preset candidate.'
argument-hint: '<Shadertoy URL>'
---

# Add a preset candidate

Adds one Shadertoy source to the candidate list. This skill only records the candidate; it does
not screen, convert, or change the status of an existing entry.

The source-of-truth tracker is
[../preset-convert/references/presets.md](../preset-convert/references/presets.md).

## Procedure

1. Require a Shadertoy URL in the form `https://www.shadertoy.com/view/<ID>`. Extract the shader ID
   from the `/view/` path. If the user did not provide a URL, ask them for one; do not choose a
   shader from the browser or infer one from context.
2. Read the tracker and search for the ID across all statuses. If it is already present, do not add
   a second row or change its status/date. Report the existing entry and stop.
3. Open the supplied Shadertoy page in the browser and read its displayed shader title and author.
   Use the title as the `Preset` value; when the author is available, prefix it as
   `<author> - <title>` only if that matches the tracker's existing naming style. Do not copy
   shader source or begin a conversion.
4. Add one row immediately below the table header using today's local date and status `candidate`:

   ```markdown
   | <title or author - title> | [<ID>](https://www.shadertoy.com/view/<ID>) | candidate | YYYY-MM-DD | |
   ```

   Escape any `|` in the title as `\|` so it does not break the Markdown table. Keep the existing
   row order otherwise. If the page cannot be loaded or its title is unavailable, use the ID as the
   `Preset` value and note that the title could not be retrieved; do not fabricate metadata.
5. Re-read the changed section and verify the row links to the extracted ID, uses status
   `candidate`, has a valid date, and is the first data row. Report the title, ID, and tracker path.

## Boundaries

- Do not mark the candidate `in progress`, `complete`, `converted`, or `skipped`.
- Do not modify or reorder existing entries except to place this new row at the top.
- Do not add a duplicate ID, even if its existing status is not `candidate`.
- The existing `/preset-convert` workflow owns screening, conversion, and subsequent status changes.
