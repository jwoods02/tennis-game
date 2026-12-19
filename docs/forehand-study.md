# 4F4: the step, strike and first recovery

19 December 2026 · [Gate 3 is open](rebuild.md#gates). James decides whether this looks and feels like one stroke. The two-metre approach below is a proposal for gate 4.

## Review checkpoint

James preferred the start of `v003_Drive` (Load & drive). It now plays in the [mixed feeds](rebuild.md#captured-pair) with the two-handed 3B5 backhand. Compare it with `v003_Step` (Step & recovery) in **Library → Forehand** and use **Try in drill** to play either for one session. The numbered default on this Mac remains `v003`. The late contact gap and the delay when steering left remain open.

The next decision is whether to bring a small movement test forward within gate 3. Try a two-handed ready stance, split, short lateral adjustment and change of direction under stick control, then bring 4F4 back into that test. Compare releasing the stick, reversing and carrying on in the same direction. A stretched player may need another braking step before they can turn. The player's momentum, supporting foot and input should determine the exit.

James uses [Tennis Studio](../README.md#see-the-animations) to see the current game and compare it with the drill. The animations in the game are the accepted starting point. A note can refer to one frame or a range, and James can copy the context into chat. Sequencer and Control Rig remain the editable source. The change in gate order is still a proposal.

## Play the comparison

From `unreal-game` on this Mac, run one at a time:

```sh
./launch.command forehand v002 -Close
./launch.command forehand v003 -Close
./launch.command forehand v003_Step -Close
./launch.command forehand v003_Drive -Close
```

1. Leave the stick centred and tap **Space** or **A** when the ball crosses the net. Watch the right shoe as the shoulders turn, the front foot through contact and the racket over the left shoulder. Use **V** or **D-pad up** to check the match view. Does the step carry weight at speed?
2. Nudge right just before the press. Release, then hold left as the racket wraps. Judge whether you can leave when you expect and whether the first step back follows the shot.
3. Try one press at the bounce. This deliberately shortens the preparation. The player still resets between balls. The return to Epic's standing idle and that reset are separate events.

`forehand` selects the highest numbered local bake (v003 here) or the game forehand if there are none. The two game animations are in Git. Editable takes, alternatives and films stay local.

The side-by-side films in `unreal-game/Saved/Film` show both normal speed and quarter speed:

| Film | Left | Right |
| --- | --- | --- |
| `4F4-Baseline.mp4` | v002, captured stroke | v003_Step |
| `4F4-Takes.mp4` | v002 | v003, first edit |
| `4F4-Step.mp4` | v003 | v003_Step, including the feet up close |
| `4F4-Inputs.mp4` | v003 | v003_Step, moving in and pressing late |

## What changed

v002 has 0.49 s to contact and 0.35 s after it. The 0.20 s montage blend consumes much of the turn and the 0.30 s fade starts almost immediately after contact. v003 gives that turn time to show. All 85 captured samples matched v002 at the tested points in the native sequences. In play, the feet slide apart as the player leaves idle, and the rear foot slides back along the court as the montage ends.

The live sample graph runs the montage through Offset Root Bone, Remap Curves, Foot Placement and Leg IK before collecting pose history. It maps `contact_l` and `contact_r` to foot speeds with `(1 − contact) × 100`. Adding just those curves to v003 held the front foot but still left 26–28 cm of rear foot travel near the floor during the fade.

`v003_Step` uses those existing nodes and a copy of the body rig. It narrows the initial pose, takes a short right step during the blend, lets the left foot catch the weight after the swing and lifts the right foot back. The wrap rises from frame 65, 0.16 s after the contact marker. In the bake, minimum distance from the grip-to-string-centre line to the left shoulder joint over frames 65–95 rose from 2 to 13 cm. Check it from the side; joint distance alone cannot establish clearance of the whole racket. No runtime joint corrections, graph changes or new hit rules.

## What the films measured

Two centred attempts per clip, match camera first, then close. The second press and flight fall at a slightly different point in the frame. The first row gives clip timing. Elsewhere, paired values refer to the two attempts. Frame offsets are at 60 fps relative to the game's hit decision.

| Measurement | v002 | v003 | v003_Step |
| --- | ---: | ---: | ---: |
| Contact / clip length (s) | 0.49 / 0.84 | 0.77 / 1.34 | 0.77 / 1.42 |
| Shoulder line from baseline at −29 (°) | 24 / 23 | 116 / 113 | 116 / 113 |
| Last frame at full montage weight | +3 / +4 | +17 / +16 | +21 / +21 |
| First frame back at zero weight | +21 | +34 | +39 |
| Root forward at +50 (cm) | 67 / 68 | 70 / 70 | 70 / 70 |
| Right forefoot net displacement, −26 to −10 (cm) | 15.7 / 16.2 | 0.7 / 0.6 | 0.3 / <0.1 |
| Left forefoot net displacement, −9 to +10 (cm) | 8.2 / 4.9 | 3.8 / 3.6 | <0.1 / <0.1 |
| Live ball to string centre at decision (cm) | 0.6 / 9.5 | 0.3 / 9.7 | 1.5 / 10.9 |

All three reach about 123° of turn and unwind to 17–18° at contact. The difference is when the turn becomes visible. v003_Step reaches a narrower peak ankle separation on entry (41–45 cm, down from 52–54). The root travels about 63 cm forward by contact. These are measurements of the evaluated mesh, including blending and warping.

**Shoe travel.** Sum horizontal travel only on frame pairs where the average forefoot bone height is below 4.5 cm (standing is about 3.2 cm). From −46 to −26 the right foot went from 26.6 / 24.9 cm on v003 to 3.4 / 6.3 cm. From +20 to +43 it went from 31.3 / 29.2 to 4.4 / 4.0 cm. The foot still travels about 30 cm overall but rises to 8.1 cm. This proxy includes pivots and says nothing about pressure. There is still low foot travel during push-off.

**Input.** The first moving attempt needed 17 cm of warp versus 1 cm centred. Right forefoot drift during the load fell from 11.7 to 1.0 cm, but the left foot still travelled 18 cm low on entry. With left held from +21 the capsule first moved left at +21 on v003 and +23 on the study, about 33 ms later. By +50 it was 86 cm left of centre versus 98 cm on v003. Decide in play whether the stronger finish is worth that cost.

**Contact.** The moving attempt was 1.5 cm from the live ball. At the bounce the game ran the swing at 1.5× and skipped 0.04 s. The ball was 14.8 cm from the strings' centre and 13.9 cm off the face, against 12.5 and 11.6 cm on v003. Both counted as returns. The existing 40 cm horizontal / 60 cm vertical tolerance uses the planned point. On the second centred attempt the live ball was still about 3.7 cm short of that point, one 240 Hz simulation step. These are instantaneous distances before launching the return. A late press still looks rushed. Check timing and the blend on late swings separately before promoting a take.

### Checking a sliding foot in Studio

James spotted the right shoe sliding backwards on the isolated side view at F20–41, before the F46 contact marker. The first Studio recorder extracted root motion and left the mannequin in place. Both `v003` and `v003_Step` actually move forward 50.8 cm over that interval. Unreal's single-node player reads the sequence's extraction flag even when extraction is disabled on the player. Isolated filming now turns extraction and root lock off on a temporary copy. The original baked assets and the gameplay montage keep their existing settings.

Compare the saved pose, the isolated film's `PreviewPose:` log (zero-based frame, root position and rotation error, then world positions for root, left and right forefeet), and the drill's `StrokePose:` log aligned to the hit. The corrected isolated Step film matches the saved motion: the rear forefoot stays within 0.7 cm of its F20 position through F32 and moves about 9 cm by F41 as the heel rises. The front forefoot moves 2.4 cm from F41 to F53. In the centred drill the evaluated front forefoot holds through that interval. These are horizontal bone displacements; judge the quality of the pivot from the film.

### Matching the step to a moving capture

James spotted a lurch at F17–21. The hand-keyed turn held the root still until the first 4F4 sample, which was already moving at about 1.5 m/s. Five takes sharing that turn had their largest pre-contact change in horizontal hip velocity at F17 (1.23 m/s in one frame). The same abrupt start appeared in the centred drill.

Load & drive uses Sequencer curves to build speed from the right plant. The root and body offset meet the capture at its recorded velocity, with the right foot target compensating for root travel. From animation F24 through the end, 15 sampled bone positions matched Step at every 100 Hz sample. In two centred attempts, the largest one-frame change in hip velocity around the join (F14–23 relative to the F46 marker) fell from 1.10 / 0.81 to 0.13 / 0.13 m/s. Both attempts returned the ball. The measurement locates sudden changes; watch the knee, hip and supporting shoe together to judge weight transfer.

## Repeat the study

Run `./launch.command film 4F4 v003_Step` and `./launch.command film 4F4 v003_Step input` separately. Substitute `v003` to repeat the control. The film replays stick and button events through the controller with the live ball. It records the controller CSV before pose evaluation. For the evaluated pose, use each `.log`'s `StrokePose:` lines: clock, slot weight, shoulder angle, then world positions in cm for root, pelvis, left and right ankles, left and right forefeet, strings, ball and capsule. The last row before `Rally: hit` or `miss` is frame zero for that stroke. Check the MP4 at frames 139 and 395 (zero-based) and on either side.

On this Mac, `LS_4F4_Take004` holds Step and `LS_4F4_Take005` holds Load & drive. **Finish** jumps to the last captured frame, 84. Scrub on to 114 to inspect the recovery. To recreate the studies elsewhere, open the original in [Stroke Studio](rebuild.md#stroke-studio) and bake a numbered baseline first. Then in the editor's Python console:

```python
import stroke_studio as st
st.new_take(28, 48, 30, step=True)
st.bake(study="Step")
st.new_take(28, 48, 30, step=True, drive=True)
st.bake(study="Drive")
```

The suffix attaches to the latest local number. Named bakes refuse to overwrite an existing asset. A normal panel bake makes a new numbered version. The foot curves use fixed timeline frames on tagged step takes; adjust `step_contacts` if you retime the feet. The first 65 captured samples of the study matched v003 at the tested points through contact. After saving, reopening and baking the recipe again, all 143 frames matched the study at 14 sampled bone transforms, including the racket bone and foot targets. Both contact curves matched too.

## What the capture can supply

The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology.

- **[3DTennisDS](optical-capture.md).** The 20 local archives contain 202 C3Ds. The converter found 201 named trials and accepted 62 forehands and 80 backhands. The median usable forehand has 0.51 s before the estimated strike and 0.38 s after. Keep the solved segment orientations and racket markers. The strike is a shaft crossing estimate; there is no measured ball impact.
- **4F4 is a forward step.** Over the quarter-second either side of that estimate, the pelvis moves 27 then 7 cm forward and just 2 then 0 cm left. The first sample already has a lifted left foot and about 116° of shoulder turn. End the approach with the player braking and the right side loaded. Reserve mirrored 1F4 for a running hit (40 then 49 cm farther right) and 2F7 for a lower stretch (25 then 16 cm right). These are alternatives to inspect if a player is still moving outwards.
- **[Emmerson et al., 200 Hz](court-capture.md).** Among 93 court trials, `P14-03.trc` gives a useful timing reference. From 1.025 s before right-hand speed peak at sample 3492 to that peak, the smoothed hip midpoint moves 115 cm right, only 6 cm in the last 0.30 s. It comes 76 cm back in 0.80 s. The right foot appears to support from −0.50 to +0.11 s, the left from −0.16 to +0.21 s. The right catches again around +0.26 s and the left around +0.54 s. `P14-04` at sample 2498 travels 119 cm right and 67 back with more forward movement. These are unscaled trajectories and estimated support times relative to a hand speed peak. They supply no racket, joint rotations or foot pressure.
- **[Match reference 01](footwork-reference.md#what-to-look-for).** Watch 06:01.10–06:02.04 in the original. The player brakes, turns while gathering, then steps out to strike. Compare 04 for the extra outward stride on a running reach. Keep these videos for visual timing only.
- **Epic's Game Animation Sample.** The local UEFN mannequin folder has 1,879 sequences. I sampled all 14 named shuffles and examples of rightward starts, stops and loops. `M_Neutral_Run_Shuffle_RR_to_RL_Lfoot` covers 9.92 m in 2.83 s, swaps foot order, keeps the hands at least 39 cm apart and carries our projected string centre through heights of 60–149 cm. It gives a useful speed comparison. It lacks the two-handed racket carry, split, coiling adjustment and balanced return we need.

## After approval: one ball two metres right

Measure the two metres at the intended strike. 4F4 reaches 88.5 cm right from its starting root, leaving about **1.11 m** to cover under stick input. It also needs room to step forward. Test the following on one repeated feed:

1. Author a low, two-handed ready loop and a split around the machine launch. Let the stick choose the push. Try one rightward push and gather with the shoulders already turning, then match the right support and forward speed at the 4F4 handoff. A late start should leave the ball out of reach. Add a crossover only if the travel and time warrant it.
2. Keep Character Movement and the sample Animation Blueprint. Try a tennis set selected with Chooser and Pose Search for the steerable steps. Keep the timed montage for the commitment, with small residual placement by Motion Warping. At the first viable landing blend back into a leftward recovery or the balanced ready loop according to the stick. Check neutral, hold, release and reverse, including a deliberately late change. Measure capsule and shoe motion together before adjusting speeds.
3. The source of the steps is open. One option is to film a consenting player doing this feed from the front and side, with court lines and the bounce visible. Use that timing to key the steps, off hand and racket directly in Control Rig. Another option is an offline [AnimGenOffline/Kimodo](rebuild.md#generating-what-is-missing) passage with a lateral path and foot and hip targets from P14. Keep the fast 100 Hz captured strike. Try one native clip in play before doing more.
