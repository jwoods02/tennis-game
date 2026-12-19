# Baseline

A singles tennis game. The active project is [unreal-game](unreal-game/), built on Epic's character stack in Unreal Engine 5.9. See the [development philosophy](docs/development-philosophy.md) and [rebuild plan](docs/rebuild.md).

## Play the current build on Mac

Install Xcode, Unreal Engine 5.9 and Epic's Game Animation Sample using the [setup notes](docs/rebuild.md#run-it).

- [Play.command](unreal-game/Play.command) runs six mixed feeds with [Load & drive](http://127.0.0.1:8724/#animation=Forehand&view=Close) and the [two-handed backhand](http://127.0.0.1:8724/#animation=Backhand&view=Close). Move with WASD or the left stick. Press **Space** or **A** before the bounce. **V** changes cameras.
- [Play Footwork.command](unreal-game/Play%20Footwork.command) tries a [ready stance, split step and lateral shuffles](docs/rebuild.md#footwork-comparison) on the same feeds. Use **Play.command** for the original movement.
- [Play Forehands.command](unreal-game/Play%20Forehands.command) repeats one feed with the latest numbered local 4F4 bake, falling back to the game forehand. See the [forehand playtest](docs/rebuild.md#forehand-playtest).

The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology.

## See the animations

Open [Tennis Studio.command](tennis-studio/Tennis%20Studio.command) to browse [Tennis Studio](http://127.0.0.1:8724/) on this Mac. Keep its Terminal window open. Playback needs Python 3 and FFmpeg, including `ffprobe`. **Sync Unreal** reads saved tennis animations using Unreal in the background. The library and films stay available with Unreal closed.

- [In game](http://127.0.0.1:8724/#tab=game) opens on the strokes **Play.command** can select. The six movement examples show Epic’s Motion Matching under stick input, from standing idle to a sprint reversal.
- [Library](http://127.0.0.1:8724/#tab=library) groups saved Unreal animations by action and take. The game strokes appear once each, with their gameplay and isolated views together. Expand **Forehand → 4F4** for local alternatives such as **Step & recovery**. **Where it plays** links back to the game and drill defaults.
- [Drills](http://127.0.0.1:8724/#tab=drills) starts with the test. Expand **Moving entry** to try the same approach with different takes. Camera angles sit inside each take. **Try in drill** uses that take for one session. **Play mixed feeds** uses the regular game strokes. **Play without ball** lets you move freely.
- Under **Drills → Footwork study**, open [step left to the backhand](http://127.0.0.1:8724/#animation=%2FGame%2FTennis%2FMovement%2FA_Left&tab=drills&view=Close) or [recover to the forehand](http://127.0.0.1:8724/#animation=%2FGame%2FTennis%2FMovement%2FA_Right&tab=drills&view=Close). **Compare with game** aligns both versions at the hit decision.
- [Footage](http://127.0.0.1:8724/#tab=footage) holds [real footwork examples](docs/footwork-reference.md), edited comparisons and earlier recordings.

Click the animation title to jump between takes. In **Library**, filter by role and scenario, including clips without footage. Search by name, Unreal path, sequence or tennis labels. Expand **Animation & recording details** to see the saved animation, source and measurements.

Open **Recordings** above the player. **Generate** films a missing view and **Regenerate** replaces a view with a fresh recording. Each row runs Unreal once, sometimes capturing two attempts together. **Generate missing** runs the missing rows for that clip in sequence. Studio disables recording while another capture is using Unreal. Click a film’s date or warning to see what changed. **Unverified recording** means Studio lacks enough information to check an older film. See [how Studio checks recordings](docs/rebuild.md#tennis-studio).

Press **Space** to play, **C** for contact, **← / →** to step, **I / O** to mark a range. Type a note and **Copy prompt** to paste the animation, scenario, camera and frames into chat. **Save note** keeps it on this Mac. No message is sent. Film frames start at zero; the player clock starts at the beginning of the selected action.

To refresh the entire regular game, [Film Current Game.command](unreal-game/Film%20Current%20Game.command) syncs the catalogue and runs four silent captures in sequence. The last complete set stays available until the new one finishes. The catalogue, recording data, notes and [films](docs/forehand-study.md#repeat-the-study) stay local under `Saved/TennisStudio` and `Saved/Film`.

## Earlier prototypes

The [native Unreal prototype](unreal-prototype/) has rallies against the CPU. Its [playtest log](docs/playtesting.md#baseline-rally-v2) and [physics notes](docs/physics.md#design-decisions) describe that version. The [Three.js prototype](web-prototype/) remains the reference for net play and overheads. The launchers below are for these older builds.

## Tennis Athlete Engine on Mac

Open **[Tennis Athlete Engine.command](unreal-prototype/Tennis%20Athlete%20Engine.command)** or run `./unreal-prototype/launch.command athlete`. The first launch builds the players and animation databases locally. It needs Unreal Engine 5.9, Xcode and the Metal toolchain. Set `UE_ROOT` if Unreal lives outside `/Users/Shared/Epic Games/UE_5.9`.

Look for **ATHLETE** beside **BASELINE** on the warm-up screen. You play in blue. Move with **WASD** or the **left stick**, then press **Enter** or **A** for a feed. Move towards the bounce before choosing the shot. Once you press, the stick aims and your player tries to complete the approach.

- **B** hits topspin. Tap and aim across court for an angle. Hold through contact for a safe return with the default assists. Release in the green for a drive.
- **Space / A** hits flat, **X** slices and **Y** lobs. Choose a fresh direction to recover as you land.
- **R** retries the incoming ball. **T** replays your inputs. **P** adjusts the opponent and assists. **G** shows movement and shot guides, **C** moves in close and **H** hides the HUD.

See [the athlete guide](docs/tennis-athlete.md) for practice ideas, controls, capture coverage and checks. The earlier launchers below still open their own versions.

## Motion Matching on Mac

Open **[Motion Matching.command](unreal-prototype/Motion%20Matching.command)** or run `./unreal-prototype/launch.command match`. The first launch builds an Unreal Animation Blueprint, a Chooser and the animation databases locally. Check for **MOTION MATCHING** above the score. Both players use the graph in the playable rally.

Move with WASD or the left stick. Press Enter or A to start. Hold B through contact and move back towards the middle. Watch the difference between a short adjustment and chasing a ball wide, how early the shoulders turn, and whether the player can load the next shot without a reset. C changes the camera. M marks a moment. R retries the incoming ball and T replays inputs with current settings. See [rally controls](#rally-against-the-cpu-on-mac).

[Movement Lab](#movement-lab-on-mac) keeps the previous playtest available. The [animation roadmap](docs/roadmap.md) explains how we compare complete points and keep each major change reversible.

## Movement Lab on Mac

Double-click **[Movement Lab.command](unreal-prototype/Movement%20Lab.command)** or run `./unreal-prototype/launch.command movement`. The first launch builds the local Unreal skeletal player and Pose Search database. Look for **MOVEMENT LAB** above the score. [Play Rally](#rally-against-the-cpu-on-mac) stays available as the original comparison.

Move with WASD or the left stick before starting. Run wide, reverse and watch the outside shoe against a line. **Enter or A** starts the point from the baseline. Try to keep a rally going with B held through contact, then chase a wide ball and recover for the next one. Use [the rally controls](#rally-against-the-cpu-on-mac) for every shot, assist and replay.

Press **C** for a close view and again to return to the match camera. **M** or D-pad down marks a moment during a point. **R** retries the last incoming ball and **T** replays your inputs. Look for a change in rhythm between small adjustments and a full sprint, a loaded leg pushing the player back and the free arm helping balance the stroke. The [racket carry and foot contacts](docs/court-capture.md#interactive-movement) are inferred.

## Compare movement in Unreal on Mac

The [roadmap](docs/roadmap.md) starts with movement. Double-click **[Compare Movement.command](unreal-prototype/Compare%20Movement.command)** or run `./unreal-prototype/launch.command compare`. The first run builds the local skeleton, player and two animation sequences. It needs the same Unreal 5.9, Xcode and Metal setup as the rally.

Watch one 12.9-second recording of P07 on three synchronised views of the California court. A uses our procedural player, B plays the recording on an Unreal skeleton with fixed leg lengths and C adds foot and hip corrections. There is no ball, racket or live control of the athlete in this drill. The cut when the clip repeats is intentional.

| Keyboard | Xbox | Action |
|---|---|---|
| Space | A | Pause or resume all three |
| S | B | Toggle half speed |
| C | Y | Cycle through baseline, three-quarter right, front, footwork close-up and three-quarter left |
| Left / Right | D-pad left / right | Seek half a second back or forward |
| Up / Down | D-pad up / down | Pause and step forward or back by 1/60 s |
| R | X | Restart |
| M | View | Mark the time and camera in `unreal-prototype/Saved/compare.log` |
| H | Menu | Hide or show labels and controls |

Watch at normal speed before pausing. Look for a convincing plant, the heel coming up and the hips travelling through a reversal. Mark both favourites and awkward moments. A useful note is “At 4.2 s, B looks light on its feet but C sticks on the turn.” See [how the clips are built](docs/court-capture.md#native-movement-comparison).

## Rally against the CPU on Mac

Double-click **[Play Rally.command](unreal-prototype/Play%20Rally.command)** and press **A** or **Enter**. You control the blue player. Move towards the ball, hold **B** to prepare topspin and aim with the stick. Keep holding through contact for a controlled rally ball. For a bigger swing, prepare early and release in the green.

Both players choose [recorded runs and swings](docs/animation-plan.md#recorded-rally) as you play. The first session starts with Accessible shot assists, Balanced movement and a Club CPU. [Play Recorded.command](unreal-prototype/Play%20Recorded.command) opens the same game.

Both launchers need Unreal Engine 5.9, Xcode and the Metal toolchain. The game runs at 1080p in the installed editor. Set `UE_ROOT` if the engine isn't in `/Users/Shared/Epic Games/UE_5.9`.

| Xbox | Keyboard | Action |
| --- | --- | --- |
| A or View | Space or Enter | Start the rally |
| Left stick | WASD | Move. While holding a shot, aim instead. Forward aims deep. |
| A | Space | Flat drive |
| B | B | Topspin. On a slower ball, tap and aim across court for a short angle. |
| X | X | Slice with backspin and sidespin |
| Y | Y | Lob |
| D-pad up | G | Show the predicted path, bounce and contact |
| D-pad down | M | Mark this moment in the playtest log |
| Menu, then D-pad | P, then arrows | Pause and change settings. A or Enter selects an action. |
| LB / RB | Q / E | Change pause tabs to tune controls or an individual shot |
| D-pad left | R | Practise the same incoming ball |
| D-pad right | T | Replay your previous inputs with current assists |
| Right stick click | F | Toggle quarter speed in practice |
| View | Backspace | Leave practice and resume the live point |

### Try the same ball again

Press **R** after a return or miss. Your live point pauses. Play the incoming ball from the same position and momentum, then inspect the dashed intended flight and solid actual flight at the bounce. The left panel shows preparation, balance, spacing, raw and assisted timing, pace, spin, net clearance and depth. Positive timing is late. The racket diagram shows where the ball met the strings. Press **R** again for another attempt, or **Backspace** to continue the match with its original score.

To isolate one setting, hit a topspin shot slightly late. Press **P** and use **E** to reach Topspin. Reduce **Release correction** with the arrows, then press **T**. This replays the same stick and button inputs with the new setting. Repeated **T** runs keep the same inputs. Playing another attempt yourself records a new set. The Practice tab offers the same actions on a controller.

### Tune how it plays

**Accessible** helps with timing, recovery and safe aim. **Balanced** gives you manual recovery and more control near the lines. **Simulation** requires a release, with minimal automatic movement. Editing a slider makes the setup **Custom**. Resume to save the current setup locally. On Match, choose slot A or B and select Save or Load to compare two setups. The three files live in `Saved/ShotAssists0.txt` through `ShotAssists2.txt`.

Each of Flat, Topspin, Slice and Lob has separate footwork, timing, centring, swing technique, emergency reach and aim settings. The Controls tab changes hold behaviour, braking, preferred wing, contact phase, recovery, preparation, shot switching and stick smoothing. Change **Movement** separately to compare [starting and stopping](docs/physics.md#movement).

### Play a point

Each point starts with a feed to you. Games use deuce and advantage. There are no serves or sets yet. For a tougher opponent, pause and change **CPU level** to Competitive.

Choose **where to meet the bounce** by moving before you load. Read the highlighted phase below the shot buttons. Once you hold a shot the contact is set and the stick aims.

| Phase | Footwork | Trade-off |
| --- | --- | --- |
| Rise | Step in and meet the ball early | Rush the opponent. The green release window is tighter. |
| Apex | Settle near the top of the bounce | Standard timing and pace when the peak is in reach. |
| Drop | Back up while the ball is coming in | Get more timing margin and load longer to generate pace. |

On a lob, begin backing up early. Hold a shot when Drop lights up to finish the retreat while charging. The back fence limits how long you can wait on a deep lob.

The bar shows when to **release** for the chosen contact. Green is centred 155 ms before the hit. The marker freezes when you let go. A green release can still miss if you're too close to the ball or too far away. In Simulation, **Release now** means you can still attempt a late swing while the ball is within reach. Holding all the way through misses.

Against a fast ball, tap flat or topspin to **block it back**. A quick defensive swing tends to send the ball deep through the middle. Get your feet set and time the release well to steer it towards the lines. For a short angle, aim wide and use a short topspin swing. Crowded contact can still send the ball long.

Start moving towards a wide ball, then hold a shot button. The player continues the approach while you aim. The dashed ring marks the setup, with mint for good spacing, amber for a difficult return and coral for a ball you still need to chase. From a standstill the player can adjust up to 1.25 m. For an inside-out forehand, start moving around the ball before loading. **Forehand preference** gives the forehand more weight when both stances are reachable.

A full load takes 620 ms including any early preparation. Switch strokes before the shot choice locks, 180 ms before contact on Accessible or 260 ms on Balanced. After a 240 ms plant, steer back into court. Moving the stick overrides automatic recovery.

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
| `./launch.command compare bake` | Regenerates the local Unreal comparison assets. |
| `./launch.command match bake` | Rebuilds local tennis clips, search assets, Chooser and Animation Blueprint. |
| `./launch.command match check` | Checks both animation graphs during the warm-up and a seeded rally. Append `-Film -FramesTo=8.01` for frames in `Saved/MotionMatching/Frames`. |
| `./launch.command movement check` | Drives two reversals, a stop and a 33-second rally. Checks the loaded outside foot, split selection, native pose and grip, and contact events. Append `-Film -FramesTo=8.01` to save turn and rally frames under `Saved/Movement/Frames`. |
| `./launch.command compare check` | Checks native playback against the capture and saves two views in `Saved/Comparison60.png` and `Saved/Comparison120.png`. |
| `./launch.command check` | Tests ball flight, shots, movement and scoring, then compares the numbers with the saved baseline. |
| `./launch.command check accept` | Saves the new numbers as the baseline after a deliberate change. |
| `./launch.command practicecheck` | Checks input replay, tuning, a manual retry and returning to the point. Add `screens` for rendered menu and review captures in `Saved/Practice/`. |
| `./launch.command recorded check` | Checks both players’ contacts, grip and racket placement over a 33-second automatic rally. |
| `./launch.command recorded drills` | Checks 20 feeds, recovery in both directions and an on-time backhand against a last-tick release. |
| `./launch.command recorded film` | Films the same rally as `Saved/Recorded/Recorded.mp4`. Needs FFmpeg. |
| `./launch.command capture film` | Saves each capture take as `Saved/Capture/Take01.mp4` and so on. Add a `.opt` file to film other takes. Needs FFmpeg. |
| `python3 -B Scripts/coverage.py` | After `check`, estimates how many balls the [court recordings](docs/animation-review.md) could play in each movement setting. Needs NumPy. |
| `python3 -B Scripts/stitch.py LOG FOLDER` | Plays a `recorded check` log with [court recordings and optical racket motion](docs/animation-plan.md#stitched-replay) and writes a take for `capture film`. Needs NumPy and the source trials. |
| `python3 Scripts/playtest.py` | Summarises your latest rally. Add `--point 3` for one point or `--practice` for the repeated attempts. |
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

- Start with the [roadmap](docs/roadmap.md) for the current experiments. The [Animation North Star](docs/animation-north-star.md) records the original design. [Shot preparation and controls](docs/shot-preparation.md) follows a topspin input from the first press through recovery.
- The [animation plan](docs/animation-plan.md) describes animation in the existing rally.
- The [animation review](docs/animation-review.md) measures how much of a logged rally the recordings can play, and why the rest fails.
- [Vision](docs/vision.md) and [gameplay](docs/gameplay.md): what we're making and what the player controls.
- [Physics](docs/physics.md) and [animation](docs/animation.md): how a shot works and how to make it look convincing.
- [Playtesting](docs/playtesting.md): how to test a change, what each playtest taught us and how to read the local logs.
- [Groundstroke](docs/optical-capture.md) and [footstep](docs/court-capture.md) captures: sources, credits and how to rebuild the motion data.
- [Engine research](docs/engine-research.md) and [roadmap](docs/roadmap.md): what to try next and how to decide.

Keep each playable version self-contained at the top level. Keep shared findings in `docs/`. A new engine should never be required to run the web game.
