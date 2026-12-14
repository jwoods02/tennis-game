# Baseline

A singles tennis game. The [native Unreal prototype](unreal-prototype/) has baseline rallies against the CPU. The [Three.js prototype](web-prototype/) remains the reference for net play and overheads.

## Rally against the CPU on Mac

Double-click **[Play Rally.command](unreal-prototype/Play%20Rally.command)** and press **A** or **Enter**. You control the blue player. Move into position, hold the shot button to aim and release in the green. Move yourself back towards the middle after the shot.

Both players choose [recorded runs and swings](docs/animation-plan.md#recorded-rally) as you play. The rally starts on Balanced movement against a Competitive CPU. [Play Recorded.command](unreal-prototype/Play%20Recorded.command) opens the same game. For comparison, run `./launch.command classic` from `unreal-prototype` for the original animation and Sharp movement.

Both launchers need Unreal Engine 5.9, Xcode and the Metal toolchain. The game runs at 1080p in the installed editor. Set `UE_ROOT` if the engine isn't in `/Users/Shared/Epic Games/UE_5.9`.

| Xbox | Keyboard | Action |
| --- | --- | --- |
| A or View | Space or Enter | Start the rally |
| Left stick | WASD | Move. While holding a shot, aim instead. Forward aims deep. |
| A | Space | Flat drive |
| B | B | Topspin. Tap and aim across court for a short angle. |
| X | X | Slice with backspin and sidespin |
| Y | Y | Lob |
| D-pad up | G | Show the predicted path, bounce and contact |
| D-pad down | M | Mark this moment in the playtest log |
| Menu, then D-pad | P, then arrows | Pause and change CPU level, court, air or movement |

Change **Movement** in the pause menu to compare [starting, stopping and ball pace](docs/physics.md#movement) with the same animation.

Each point starts with a feed to you. Games use deuce and advantage. There are no serves or sets yet. For an easier opponent, pause and change **CPU level** to Club.

Choose **where to meet the bounce** by moving before you load. Read the highlighted phase below the shot buttons. Once you hold a shot the contact is set and the stick aims.

| Phase | Footwork | Trade-off |
| --- | --- | --- |
| Rise | Step in and meet the ball early | Rush the opponent. The green release window is tighter. |
| Apex | Settle near the top of the bounce | Standard timing and pace when the peak is in reach. |
| Drop | Back up while the ball is coming in | Get more timing margin and load longer to generate pace. |

On a lob, begin backing up early. Hold a shot when Drop lights up to finish the retreat while charging. The back fence limits how long you can wait on a deep lob.

The bar shows when to **release** for the chosen contact. Green is centred 155 ms before the hit. The marker freezes when you let go. A green release can still miss if you're too close to the ball or too far away.

Start moving towards a wide ball, then hold a shot button. The player continues the approach while you aim. The dashed ring marks the setup, with mint for good spacing, amber for a difficult return and coral for a ball you still need to chase. From a standstill the player can adjust up to 1.25 m.

A full load takes 620 ms. Switch strokes by pressing another shot button with more than 260 ms to contact. Let go in green for the strongest return. Holding through contact gives a late block. After a 240 ms plant, steer back into court yourself.

## Watch continuous tennis motion on Mac

Double-click [Watch Capture.command](unreal-prototype/Watch%20Capture.command) to watch the same athlete play three [recorded court drills](docs/court-capture.md#continuous-playback). Each take loops at the original speed. Watch the approach, turn and first step back. The recordings have no racket or ball tracks.

| Keyboard | Xbox | Action |
| --- | --- | --- |
| Left / Right | D-pad left / right | Previous / next take |
| Space | A | Pause or resume |
| S | B | Toggle half speed |
| C | Y | Cycle through baseline, three-quarter right, front, gameplay and three-quarter left views |
| R | X | Restart the take |
| Up / Down | D-pad up / down | Pause and step forward / back by 1/60 s |
| H | Menu | Hide or show the controls |

## Test a change

Run these from `unreal-prototype`. See [testing](docs/playtesting.md#test-a-change) for what each one covers.

| Command | What it does |
| --- | --- |
| `./launch.command check` | Tests ball flight, shots, movement and scoring, then compares the numbers with the saved baseline. |
| `./launch.command check accept` | Saves the new numbers as the baseline after a deliberate change. |
| `./launch.command drills` | Checks the classic animation on 20 scripted feeds. |
| `./launch.command rallycheck` | Checks the classic animation over a 33-second automatic rally. |
| `./launch.command drills film` | Also saves `Saved/Drills/Drills.mp4`. Needs FFmpeg. `rallycheck film` works the same way. |
| `./launch.command recorded check` | Checks both players’ contacts, grip and racket placement over a 33-second automatic rally. |
| `./launch.command recorded drills` | Checks 20 feeds, recovery in both directions and an on-time backhand against a last-tick release. |
| `./launch.command recorded film` | Films the same rally as `Saved/Recorded/Recorded.mp4`. Needs FFmpeg. |
| `./launch.command capture film` | Saves each capture take as `Saved/Capture/Take01.mp4` and so on. Add a `.opt` file to film other takes. Needs FFmpeg. |
| `python3 -B Scripts/coverage.py` | After `check`, estimates how many balls the [court recordings](docs/animation-review.md) could play in each movement setting. Needs NumPy. |
| `python3 -B Scripts/stitch.py LOG FOLDER` | Plays a `rallycheck` log with [court recordings and optical racket motion](docs/animation-plan.md#stitched-replay) and writes a take for `capture film`. Needs NumPy and the source trials. |
| `python3 Scripts/playtest.py` | Summarises your latest rally. Add `--point 3` for one point. |
| `./launch.command editor` | Opens the project with Unreal MCP on local port 18759. |

## Play the web reference

Use Node 24 or newer and pnpm. From the repository root:

```sh
pnpm --dir web-prototype install --frozen-lockfile
pnpm --dir web-prototype dev --port 5173 --strictPort
```

Open [localhost:5173](http://localhost:5173/). Press Space to start. Move with WASD or the arrows. Hold Space to aim with those same keys, then release in the green. Press **4** to practise volleys or **3** to start a fresh rally session.

## Check the web reference

```sh
pnpm --dir web-prototype test
pnpm --dir web-prototype build
pnpm --dir web-prototype smoke
```

The smoke test needs the dev server on port 5173 and Google Chrome. The other checks run without a browser.

## Project notes

- Start with the [Animation North Star](docs/animation-north-star.md) for the full design and experiment sequence. [Shot preparation and controls](docs/shot-preparation.md) follows a topspin input from the first press through recovery.
- The [animation plan](docs/animation-plan.md) covers the current replay and the next live playtest.
- The [animation review](docs/animation-review.md) measures how much of a logged rally the recordings can play, and why the rest fails.
- [Vision](docs/vision.md) and [gameplay](docs/gameplay.md): what we're making and what the player controls.
- [Physics](docs/physics.md) and [animation](docs/animation.md): how a shot works and how to make it look convincing.
- [Playtesting](docs/playtesting.md): how to test a change, what each playtest taught us and how to read the local logs.
- [Groundstroke](docs/optical-capture.md) and [footstep](docs/court-capture.md) captures: sources, credits and how to rebuild the motion data.
- [Engine research](docs/engine-research.md) and [roadmap](docs/roadmap.md): what to try next and how to decide.

Keep each playable version self-contained at the top level. Keep shared findings in `docs/`. A new engine should never be required to run the web game.
