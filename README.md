# Baseline

A singles tennis game. The [native Unreal prototype](unreal-prototype/) has baseline rallies against the CPU. The [Three.js prototype](web-prototype/) remains the reference for net play and overheads.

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

## Play the recorded rally on Mac

Double-click [Play Recorded.command](unreal-prototype/Play%20Recorded.command). The athlete only ever plays [court recordings](docs/court-capture.md), untouched, and moves on their own. Each ball is fed to where the next recorded stroke will be. You time the swing and aim it.

| Xbox | Keyboard | Action |
| --- | --- | --- |
| Hold A, then release | Space | Load, then swing. Release in the green. |
| Left stick while holding | WASD | Aim. Forward aims deep. |
| B | B | Cycle topspin, flat, slice and high loop |

This [early experiment](docs/animation-plan.md#recorded-rally) has no opponent, the balls alternate sides, and the racket is a stand-in that follows the forearm. The [stitched replay](docs/animation-plan.md#stitched-replay) uses a tracked racket swing.

## Rally against the CPU on Mac

Double-click [Play Rally.command](unreal-prototype/Play%20Rally.command) and press **X**. It needs Unreal Engine 5.9, Xcode and the Metal toolchain, and runs the game at 1080p in the installed editor. Set `UE_ROOT` if the engine isn't in `/Users/Shared/Epic Games/UE_5.9`.

| Xbox | Keyboard | Action |
| --- | --- | --- |
| X | X | Start the rally |
| Left stick | WASD | Move. While holding A, aim instead. Forward aims deep. |
| Hold A, then release | Space | Load, then swing. Release in the green. |
| B | B | Cycle topspin, flat, slice and high loop |
| Y | Y | Show the predicted path, bounce, contact and setup position |
| D-pad down | M | Mark this moment in the playtest log |
| Menu, then D-pad | P, then arrows | Pause and change CPU level, court, air, shot and movement |

Set **Movement** to Human to try [human starting and stopping](docs/physics.md#movement) with a slower ball. Sharp is the rally as it has played until now.

Each point starts with a feed to you. Games use deuce and advantage. There are no serves or sets yet. For an easier opponent, pause and change **CPU level** to Club.

The bar shows when to **release**. Green is centred 155 ms before planned contact, with 78 ms on either side. The marker freezes when you let go. A green release can still miss if you're too close to the ball or too far away.

Hold A while running to keep your momentum. With time in hand, your player eases off and sets their feet at least a quarter of a second before contact. The game can adjust your position by up to 56 cm in the last 380 ms. After hitting, your player carries their momentum through the plant for 240 ms, then follows the stick. There's no automatic return to the middle.

## Test a change

Run these from `unreal-prototype`. See [testing](docs/playtesting.md#test-a-change) for what each one covers.

| Command | What it does |
| --- | --- |
| `./launch.command check` | Tests ball flight, shots, movement and scoring, then compares the numbers with the saved baseline. |
| `./launch.command check accept` | Saves the new numbers as the baseline after a deliberate change. |
| `./launch.command drills` | Replays 20 scripted feeds and checks every pose. |
| `./launch.command rallycheck` | Replays a 33-second automatic rally and checks every pose. |
| `./launch.command drills film` | Also saves `Saved/Drills/Drills.mp4`. Needs FFmpeg. `rallycheck film` works the same way. |
| `./launch.command recorded film` | Films 40 seconds of the recorded rally with a scripted player as `Saved/Recorded/Recorded.mp4`. Needs FFmpeg. |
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
