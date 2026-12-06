# Performance

Measured on the author's laptop (Plasma 6, Wayland) with `scripts/bench.sh <label> <seconds>`, which reads
the running island's CPU time, resident memory and context switches (wakeups) from `/proc`.

## Music playing, compact pill (live level bars)

| Step | CPU | Wakeups/s |
|---|---|---|
| Before (start of the optimisation pass) | 5.4 % | 674 |
| Level bars redraw at most every 70 ms, whole pixels | 4.5 % | 419 |
| Edit-mode poll every 3 s (was 1 s), battery poll 60 s | 2.3 – 3.5 % | 190 – 290 |

What a playing song still costs is mostly the audio level stream itself (Plasma's `VolumeMonitor`, about
25 updates a second) plus the redraws of the four bars. Turning "live bars" off in Settings → Look uses
a looping animation instead.

## Music paused, compact pill (clock)

About 1 % CPU and 35 wakeups/s after all the changes above.

## What changed and why

- **Edit mode** (`Main.qml`): Plasma does *not* announce it (setting `editMode` sends no `PropertiesChanged`,
  despite the introspection saying "emits-change"), so the poll stays, slowed from 1 s to 3 s and paused while the island is hidden. A single call costs about 0.1 ms of
  CPU (measured on its own); in the whole app the 3 s poll adds about 0.2 % (paused: 0.95 % with no poll, 1.1–1.3 %
  with it). Detection lags by up to 3 s. An earlier note here blamed 30 ms per call; that was measurement noise.
  `SystemStatus::onShellChanged` still follows the signal where Plasma sends it.
- **Battery** (`Main.qml`): UPower pushes charger changes; the poll is only a backstop for the charge level, 60 s.
- **Clock text**: refreshed on the minute boundary (`L.msToNextMinute`) instead of a fixed 15 s poll.
- **Level bars** (`Bars.qml`): throttled with a trailing flush, so the last level always shows.
- **Hidden or under a full-screen app** (`Island.dormant`): no level stream, lyrics lookups, clock ticks,
  bar animation or idle animation while the island is tucked away.
- Checked and left alone: the cover is decoded at 128 px (`CoverArt.qml`), the lyrics ticker only runs while
  the lyrics drawer is open, the song clock only ticks while peek, panel or a lyric line reads it.

## Memory

About 270 MB resident, but only about 90 MB is the app's own heap (`RssAnon`); the rest is shared GPU
driver and Qt libraries mapped from disk (`RssFile`), which other programs share.

## Idle glance

Not measured yet: the island keeps showing a paused player for 5 minutes (Settings → Behaviour), so a
measurement needs the player closed first.
