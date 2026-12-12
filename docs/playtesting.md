# Playtesting

Test one decision at a time. Start with what the player felt, then compare against point logs. These are observations from small sessions, not estimates of match difficulty.

| Reference build | What we learned |
| --- | --- |
| `a6f3b8c` → `bed28f7` | Automatic contact made it possible to stand still holding Space. Moving, committing to a direction and releasing to swing created a meaningful trade-off. |
| `fadf2c5` | Players needed visible preparation, assisted spacing and a way to hit a clean shot without charging. |
| `7c1a253` → `858fec4` | The first CPU was hard to read. We added visible preparation, earlier shot selection, local logs and a grace period for held aim keys. |
| `858fec4` | James lost nine recorded points. In point six, four deep drives came back hard despite the CPU taking them below 60 cm, within 100 ms of the bounce. |
| `eb8b0ea` | Softer, central replies made attacking possible. James won one of seven points. Five losses were early releases aimed at full width, all wide. |
| `3da0965` | Safer aim, depth assistance and power drives. Two wins in six points, both finished with drives. An approach stalled at the old movement boundary after forcing a floater. |
| `382d751` | Net play added. Automated tests cover the approach, volley and lob mechanics. The next question is whether approaching feels worth the risk. |

## Reading the logs

The local Vite server appends one JSON object per completed point to `~/.local/state/baseline/playtests.jsonl`. Chrome smoke tests use `smoke.jsonl` separately. Production builds don't save these logs. Keep raw logs out of Git.

Group by `session`, `round` and `mode` before comparing points. Mode 3 is competitive play. `events` holds simulation times in milliseconds, excluding pauses. `contactIfStationaryMs` is a prediction at the receiver's current depth. `firstInput` records a control change, not when the player noticed the shot. Check movement already in progress, load and release, contact height, charge, bounce, and the final reason together. Older records lack some fields.

## Next playtest

Try a deep approach, an approach off a weak ball and a deliberate retreat against a lob. Note whether the character steps the wrong way, whether the volley cue arrives in time, and whether the CPU punishes an unearned approach. Compare those points with the isolated feeds in mode 4.
