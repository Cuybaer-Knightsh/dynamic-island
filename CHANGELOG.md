# Changelog

## Unreleased

- The compact music pill shows the time of day; the song title appears for a few seconds when the song changes.
- Optional lyric line on the compact pill, switched with a lyrics button among the hover controls.
- The idle glance shows the date next to the time.
- A notification you click is removed from the saved list.
- Volume and brightness show a small level bar over the open panel.
- Settings can be exported to a file and imported on another computer (calendar addresses stay private).
- The battery tooltip shows the charge or draw rate in watts.
- Removed prayer times.
- Much lower CPU use: the edit-mode check runs every 3 s instead of every second (and not while hidden), the
  level bars redraw less often, and nothing runs while the island is hidden (see `docs/perf.md`).
- Safer: text from notifications, songs and events is shown as plain text, only https calendar addresses and web,
  mail and file links are used, meeting-link matching is stricter, and notes and to-dos are private to your user.
