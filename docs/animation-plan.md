# Animation plan

*14 December 2026. Replaces the experiment order in the [Animation North Star](animation-north-star.md#9-id-slightly-change-our-experimental-roadmap). The [animation review](animation-review.md) has the measurements behind it.*

We want to prove two things: recorded human movement can play a rally, and that rally is satisfying to play. Each step below tests one assumption and names the result that would show it is wrong. The pass marks are proposals. Change them with a reason.

## Who does what

| Who | Work |
| --- | --- |
| Claude | Game logic, the search over recordings, data tools and every check that produces a number |
| Codex | Anything judged by watching video: review reels, reference footage and capture footage |
| James | Plays each step and decides whether it feels right |

Measure whatever can be measured. Foot slide, response time and string-to-ball distance are numbers, so they stay with Claude. Codex watches for what the numbers miss. Neither replaces James playing it.

## Steps

| Step | Claude builds | Codex reviews | We're wrong if |
| --- | --- | --- | --- |
| 1. Human movement mode | A switchable mode in today's rally with human starting and stopping, and slower or closer balls to give the time back | Films of the same scripted rally in both modes | James prefers today's mode after a fair try, or coverage of the new logs stays near 60% |
| 2. Stitched replay | The animation for one logged rally, built offline from recordings with cuts and played in the capture viewer with the ball drawn | A blind reel of stitched and untouched clips | The cuts can be spotted, more than one ball in five has no fit, or the body has to be moved more than about 15 cm to follow the log |
| 3. Live selection | The stick and ball choose recordings at runtime, on the "behind you or open court" drill | Films of correct and wrong reads with the HUD off | A stick change takes more than about 100 ms to show, or a wrong read looks the same as a correct one |
| 4. Racket and contact | A racket on the recorded hand, correcting only the wrist and forearm | A blind reel of corrected and untouched swings, and a comparison with the technique videos | The strings miss the ball by more than 3 cm on over 5% of hits, or the corrected swings can be picked out |
| 5. Playable rally | Steps 1 to 4 together against the CPU | Film of a full rally beside match footage | James prefers the old rally |

Step 4 does not depend on steps 2 and 3. It can run alongside them.

### Step 1: human movement mode

[Movement.cpp](../unreal-prototype/Source/Baseline/Movement.cpp) brakes at 22 m/s² and pushes off at 21.8. Professionals average about 9 into and out of a turn. Start with braking near 9 m/s², a first step of 10 to 12, a top speed of 5.9 m/s and a carry after contact that grows with running speed. Slow the ball or place it closer in the same change, so the share of balls out of reach stays near today's 2%. Keep today's figures as the other setting.

Before James plays, run the scripted rally in the new mode and repeat the [coverage test](animation-review.md#how-many-balls-the-recordings-can-serve) on its logs. One cut with 15 trials covered 60% of today's balls. Expect more than 80%. If coverage does not rise, the movement model is not the main mismatch and the review's diagnosis is wrong.

The coverage scripts are exploratory. Add a repeatable `Scripts/coverage.py` as part of this step.

Today's steps and strokes were tuned to the old movement. They may need retuning to look right at the new pace. Judge the mode on how it plays.

### Step 2: stitched replay

This is the first time the recordings play a rally, and it needs no runtime system. Take a rally logged in step 1. For each ball, search the recordings for passages that carry the body to the contact, cut between matching poses and blend the join. Write the result as a take for the [capture viewer](court-capture.md#continuous-playback) and draw the logged ball.

Report the share of balls with no fit, how far the body had to be moved to follow the log, and planted-foot drift against the 1.9 cm the recordings already have. Balls with no fit become the list of movements to record.

If the cuts show, try a model that fills the motion between two poses, such as [MotionBricks](https://github.com/NVlabs/MotionBricks), before recording more.

### Steps 3 to 5

Step 3 ports the search to C++ and lets the simulation own the player's position, with the body kept within a short distance of it. Log every ball where no recording fits. Step 4 borrows the racket's angle from the closest [optical stroke](optical-capture.md). Write both up in more detail when steps 1 and 2 have reported.

## Video review

Codex can start the first two tasks now. The rest wait for a step.

| Task | Needs | Question |
| --- | --- | --- |
| Reference tally | Nothing | In the match windows listed in [animation](animation.md#video-references), tally every stroke by the near player. Is the player still travelling at contact? How many steps follow contact before they turn back? Is there a split step at the opponent's hit, and is the player moving during it? Roughly how far did they run, and in which direction? |
| Reviewer check | A reel with planted faults | Find the faults in a reel of capture takes. Some clips are untouched. Others have a hard cut, a sliding foot or a change of speed added on purpose |
| Step 1 | `./launch.command rallycheck film` in each mode | Where do the feet slide, float or fall behind the body in the new mode? Which mode looks more like the match footage? |
| Step 2 | The blind reel | Which clips are stitched, and at what times are the joins? |
| Step 3 | Drill films cut off at contact | Call the read as correct or wrong, and the stroke as compact or full, before the ball is hit |
| Step 4 | The blind reel and the technique videos | Which swings were corrected? Where do the grip, racket face or finish differ from the reference? |
| Capture trial | Phone footage of a real player | Which movements on the shot list were recorded cleanly, and when does each stroke happen? |

The reference tally sets targets for step 1 and checks the review's claim that players move through the ball. Report counts, with the time of each stroke, so a result can be checked.

### How a review works

1. Claude puts each reel in `~/git/docs/game/review/<task>/` as an MP4 at 60 frames a second, with a `README.md` giving the question. Reels stay out of Git.
2. A blind reel has a `key.json` listing what was done to each clip. Write the review before opening it.
3. Codex writes `review.md` in the same folder: one row per finding with the clip, the time, what was seen and how sure it is. Step through frames locally where the timing matters.
4. Whoever closes the step scores the review against the key and adds the result to [playtesting](playtesting.md).

Run the reviewer check before trusting a clean result. If planted faults go unnoticed, a reel with no findings tells us nothing. Include untouched clips in every blind reel, so false alarms can be counted too.

The capture viewer cannot save a film yet. Claude adds that with the reviewer check.

## Recording a player

The recordings have no racket, opponent, volleys or short balls, and little backward movement. A session with one good player closes those gaps. Finding a player takes time, so arrange a ten-minute trial now and let the list from step 2 decide what to record. Until then the priority is short backward and small sideways steps, then wide balls under pressure.
