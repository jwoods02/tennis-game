# Shot preparation and controls

**The player chooses how to play the point. The athlete has to make that choice with a human body.**

Hold topspin as you run out to a forehand. You should see the shoulders turn while the feet are still getting into position. Arrive early and you can load the outside leg, take the racket back and drive up through the ball. Arrive late and the same input might buy you a running forehand that keeps the point alive. You should be able to tell which one you're getting before the ball leaves the strings, even with the HUD off.

This is a playtest proposal for the [Animation North Star](animation-north-star.md). Compare the new movement against the [continuous capture viewer](court-capture.md#continuous-playback). The [current controls](../README.md#rally-against-the-cpu-on-mac) and [existing animation implementation](animation.md#unreal-rally) describe what runs today.

## What tennis games ask the player to do

These are observations about the controls described in the manuals. The animation design below is our proposal.

| Reference | Interaction | What to test in Baseline |
| --- | --- | --- |
| [TopSpin 2K25, Xbox manual, pp. 5–9](https://cdn.2k.com/topspin/topspin-2k25/manuals/xbs/TopSpin2K25_Online_Manual_%28English%29_XBS_%28For_SG.HK%29.pdf#page=5) | A timed tap favours control. Holding for power makes a mistimed shot riskier. Separate commands support running around a ball, following a shot in and playing different volleys. | Can we read a compact return, a big drive or a move towards the net from the athlete alone? |
| [Tennis Elbow 4, movements and strikes](https://www.managames.com/tennis/doc/Tennis_Elbow-Tennis_Game.html#how) | Hold the stroke through contact. The player adjusts position while you aim. Earlier preparation improves precision, and poor spacing or taking a difficult rising ball costs control and pace. | Give early preparation value even on a soft shot. A perfect release should still cost you pace if the ball crowds your body. |
| [Virtua Tennis 4, returning shots and shot types, pp. 7–8](https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/71390/manuals/VT4_G4W_MG_UK_hr.pdf?t=1732637599#page=9) | Get into position, begin the swing early to build power, then aim. Position relative to the ball affects the footing and stroke. A high ball or one taken before the bounce can produce a smash or volley. | Let one simple input produce a recognisably different response as the situation changes. |

## The topspin button

For the first playable test, try direct shot selection with **A flat, B topspin, X slice and Y lob**. This would replace today's shot cycling. Move the existing start and guide commands before trying it. Test a timed tap for control and release timing for a held stroke. Keep the hold-through-contact scheme as a comparison if release timing distracts from reading the ball.

| You do this | You should see this | What it buys you |
| --- | --- | --- |
| Move towards the bounce | The athlete pushes off, gathers and orients towards the ball. Basic preparation can begin before you press | A timed tap still has a credible lead-in |
| Press B while running | The shoulders turn and the racket starts back while the athlete keeps moving. The stick changes from movement to aim | You choose your shot and target while the athlete finishes getting into position |
| Keep holding with time and space | The legs take the load, the torso coils and the racket travels back as part of the same movement | More pace or spin becomes available, along with a greater cost for mistiming |
| Keep holding when stretched | The athlete plants the outside foot wide and makes a shorter preparation on the run | A chance to stay in the point. Holding for the same duration gives less usable power here |
| Tap near the swing cue | A compact stroke redirects the incoming pace with a shorter finish | Placement, a smaller timing penalty and a quicker recovery |
| Release a held shot | The athlete drives through the available contact. You can see an early, clean or crowded strike | Timing affects contact quality independently of power |
| Choose the next direction | The athlete lands, brakes or carries the run through, then pushes off when supported | You can recover, stay wide or follow the shot to the net |

**A hold expresses intent. The time and space to prepare determine how much of it the athlete can deliver.** On an early press, spend spare time approaching and adjusting. Time the final coil to the predicted ball. Never park the athlete at the top of a backswing, loop the loading pose or slow the whole body in proportion to the button hold.

Keep the start of a tap and a hold compatible until the input distinguishes them. If a player lets go before the large wind-up, allow a controlled finish where the movements still connect. Once committed, an early or late release carries a cost. A last-instant press cannot invent a full wind-up. On the way out, distinguish a fresh recovery direction from an aim stick the player is still holding.

On the next ball, test changing your mind. An early change from a drive to a slice should be possible when the athlete still has time to change grip and prepare. Once the forward swing begins, stay with the stroke. Give late aim changes only as much angle as that stroke can still produce.

## Five useful forehands

| Movement | Character |
| --- | --- |
| Block | Minimal preparation, redirecting pace |
| Controlled | Compact turn and balanced finish |
| Rally | Normal preparation and weight transfer |
| Attacking | Greater loading and acceleration |
| Maximum effort | Explosive drive, substantial follow-through and a recovery cost |

These are examples for the movement library. The player can vary pace, spin and placement continuously within the chosen stroke. A winner is an outcome of the point. The same attacking forehand could be a winner against a stranded opponent or an easy counter for someone who anticipated it.

**Power requires preparation, and preparation rewards anticipation.** With 100 ms left before contact, an athlete prepared for a block has already given up the biggest drive.

## Playtest with the HUD off

Repeat the same feed from the gameplay camera. Ask someone watching to call the stroke before contact. Ask the person playing when they felt committed and whether the response matched their input.

| Change one thing | What should happen |
| --- | --- |
| Tap on one feed, then hold on an identical feed | The compact return and attacking drive look different before contact. A tap can still produce a deep, accurate shot |
| Hold for the same duration from a good start and a late start | The late player has to hit on the run. The ball and recovery show the cost |
| Press very early on a slow ball | The player adjusts, loads once and swings smoothly. Look for a frozen pose or extra shuffle steps |
| Release early, on time and late after the same approach | Timing affects contact and the result. No sudden catch-up in the torso or arm |
| Aim crosscourt, then recover the other way | The old aim doesn't pull the athlete sideways. The next movement starts from a believable push |
| Send the next ball behind the recovering player or into the open court | The opponent decides after the first stroke. A correct read buys time. A wrong read requires braking and can force a block or a miss |

If the body looks good but both choices play identically, the gameplay test has failed. If the choices matter but the athlete slides, snaps or floats during the change of direction, the animation test has failed. Keep the trial alongside the original capture for comparison.

## How a live shot works

1. Predict the incoming ball's path. Consider several places and times to take it, including on the rise and after it drops.
2. Search recordings for a movement that fits the athlete's current pose, planted foot, momentum, location, time available and intended shot. Check where the strings would meet the ball and where the athlete would finish.
3. Keep alternatives open while the movements are compatible. Commit as the body loads. Preserve the approach, plant, swing, follow-through and first recovery step together wherever possible.
4. At contact, use the actual ball position, racket path, balance, timing and aim to decide the return. A slight error can cost depth or accuracy. A ball genuinely out of reach can beat you.
5. Carry the athlete's momentum into the next decision. Use the exit from this stroke to choose the next recording. Match the direction and speed of movement as well as the pose.

The same constraints apply to the CPU. A missing recording for a reasonable play is a gap in our library. Log it separately from a shot the athlete physically couldn't reach.

## The first gap we know about

The [court recordings](court-capture.md) come from an [alternating drill](https://journals.plos.org/plosone/article?id=10.1371/journal.pone.0345913). The source archive lists 93 full-resolution, eight-camera trials across 15 players. Eight groundstrokes per drill gives up to 744 examples, largely of the same pattern.

In one 81-hit automated playtest, 55 of 71 consecutive pairs of shots by the same player used the same wing. In 54 of those 55, the player moved back in one direction and then reversed. This is a sample of our game's behaviour. The clearest missing movement is a player recovering from a forehand, braking and going back out for **another forehand**. Prioritise that, compact adjustment steps, crowded replies, moving forward to a short ball and retreating under pressure.

## Other interactions to cover

- **Inside-out forehand.** Make the athlete run around the backhand early enough to create space. A late attempt can leave the body jammed and the far side exposed.
- **Follow a shot in.** Use the finish to carry momentum forward. The player still needs to split and react to a pass or lob.
- **Volley or overhead.** A ball within reach before the bounce can be blocked, punched or dropped. A high ball needs time to turn, retreat and get underneath it.
- **Serve and return.** Tie the server's load to the toss. Give the receiver a compact response when the serve takes away time.

Collect examples of these as complete passages of play. Add another recording when the available ones force a different stance, impossible recovery or unconvincing contact.
