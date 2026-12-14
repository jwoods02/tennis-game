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

Today's steps and strokes were tuned to the old movement. They may need retuning to look right at the new pace. Judge the mode on how it plays.

### Step 1 results

Built and measured on 14 December. James has not played it yet, and the films are waiting for review.

The pause menu has a **Movement** row. Sharp is the rally as before and Human is the new mode. [Physics](physics.md#movement) lists both sets of figures.

**The ball settings hold up for a scripted player.** The stand-in in `check` played 60 points at each level in one seeded run.

| | Points won | Shots a point | Out of reach |
| --- | ---: | ---: | ---: |
| Club, Sharp | 40 | 34.0 | 1 of 1,041 |
| Club, Human | 40 | 32.4 | 0 of 992 |
| Competitive, Sharp | 18 | 20.7 | 30 of 630 |
| Competitive, Human | 11 | 37.6 | 21 of 1,133 |

Competitive rallies run almost twice as long in Human. Shorten them only if James finds they drag.

**The coverage test was too blunt, so it gained a path check.** It compared where a run starts and ends. On that measure the stand-in was already covered 77–86% of the time in Sharp, and Human raised it to 86–89%. That passes the 80% mark without telling us much. [coverage.py](../unreal-prototype/Scripts/coverage.py) now also asks whether the recording stays within 25 cm of the player a quarter, half and three quarters of the way through.

| Balls a recording can follow all the way, one cut | 15 trials | All 93 trials |
| --- | ---: | ---: |
| Club, Sharp | 10% | 16% |
| Club, Human | 31% | 38% |
| Competitive, Sharp | 12% | 22% |
| Competitive, Human | 48% | 63% |
| James's 217 balls, Sharp | 12% | 18% |

Human movement lets the recordings follow three to four times as many balls. That supports the review: the shape of the run was the mismatch. It is still short of the one ball in five allowed to fail in step 2. Step 2 should use all 93 trials and more than one cut, and should look at what the remaining balls share. Club does worse than Competitive. Our guess is that its slower balls leave the player waiting, which the metronome drill never shows. That is untested.

### Step 1 video review

Codex reviewed three sets on 14 December. Its reports are in `review/`.

**Reviewer check: 8 of 10.** It flagged all six planted faults and one of the four untouched clips. It timed both cuts to within a frame, including one that skipped only 0.06 s, and both changes of speed, including the 1.2× one. It called the 4 cm slide a change of speed and mistook a real pivot for a slide. Both mistakes were marked low confidence. Trust its medium and high confidence calls. Treat a low-confidence slide as noise, and expect it to miss sliding under about 10 cm.

**Step 1 films: it picked Human as closer to the match footage, blind, with moderate confidence.** The difference shows on the widest balls, where the Human player is still travelling as the ball leaves and takes another foothold. Both films share the same fault: the body leans or travels ahead while the feet trail together and catch up late. That comes from the procedural feet, which this plan replaces.

**Reference tally: real players move through the ball.** In the match windows the near player was still travelling on 141 of 147 readable groundstrokes.

| Seen in the match footage | Count |
| --- | --- |
| One or two more footfalls after contact before turning back | 83 of 91 countable turns |
| No further footfall | 5 of 91 |
| Split step at the opponent's hit | 110 of 116 readable approaches |
| Still moving during that split | 82 of 110 |
| Run under 2 m, 2 to 4 m, over 4 m | 53, 61, 25 |

Human mode takes no extra footfall on most balls and one on the widest. The footage says one or two is normal, so the carry after contact is still too short. The court recordings have no split steps at all.

In the scripted rally film, the near player now moves through contact at 0.3–2.7 m/s. In Sharp it was under 0.15 m/s. Recorded players sit between, at a median 0.84 m/s.

### Step 2: stitched replay

This is the first time the recordings play a rally, and it needs no runtime system. Take a rally logged in step 1. For each ball, search the recordings for passages that carry the body to the contact, cut between matching poses and blend the join. Write the result as a take for the [capture viewer](court-capture.md#continuous-playback) and draw the logged ball.

Report the share of balls with no fit, how far the body had to be moved to follow the log, and planted-foot drift against the 1.9 cm the recordings already have. Balls with no fit become the list of movements to record.

If the cuts show, try a model that fills the motion between two poses, such as [MotionBricks](https://github.com/NVlabs/MotionBricks), before recording more.

### Step 2 first look

[stitch.py](../unreal-prototype/Scripts/stitch.py) searches all the recordings for the passages that best follow a logged rally and swing at each logged hit. Films are in `review/step-2/`. Nobody has reviewed them yet.

**The recordings cannot play the scripted Human rally.** On 9 of its 11 balls the player runs to the middle, stops for about half a second and goes back to the same corner. Every turn in the recordings includes a swing, and the recorded players spend 6% of a rally under 0.5 m/s against 21% in the game. The search made 5.7 cuts a ball and still had to shift the body a median 68 cm.

**Following a recorded player's rally with the other players' recordings took 1.4 cuts a ball.** The body still had to be shifted a median 30 cm a ball. The blind reel uses these clips, so it tests whether cuts and shifts are visible when the movement asked for exists.

These figures come from one untuned search. We stopped tuning it on purpose. The pass marks above were guesses, and nothing has yet shown which of them a viewer can see.

### Change of approach

The steps above take the game's rally and make the recordings follow it. Build the next playable version the other way round. The athlete plays recorded passages untouched, and the game feeds balls that those passages can reach. Widen what it can do one movement at a time, and judge each addition by playing it.

### Recorded rally

Built on 14 December. James has not played it yet.

`Play Recorded.command` starts a rally where the athlete is only ever a court recording. [rally_pack.py](../unreal-prototype/Scripts/rally_pack.py) packs eight takes, their 64 strokes and 672 places where one take can cut to another between matching poses. After each stroke [RecordedRally.cpp](../unreal-prototype/Source/Baseline/RecordedRally.cpp) carries on with the same take or cuts to another, cross-fades for a fifth of a second, and launches a feed that reaches the next recorded stroke on time. Nothing moves or re-poses the body. The player's timing, aim and shot choice decide the ball, using the same hit as the main rally.

In a 40-second scripted run the strings were within 18 cm of the ball on all 17 hits, with a median of 6 cm.

What it leaves out, on purpose:

- **Movement control.** The athlete runs on their own. None of the 672 cuts leads back to the same side, so every ball goes to the other side.
- **A real racket.** The recordings have none. The racket continues the line of the right forearm, which puts some contacts as low as 45 cm.
- **An opponent, a split step and a grip.** The fingers stay open.

Play it before adding any of these. Add the one whose absence shows most.

### Steps 3 to 5

Step 3 ports the search to C++ and lets the simulation own the player's position, with the body kept within a short distance of it. Log every ball where no recording fits. Step 4 borrows the racket's angle from the closest [optical stroke](optical-capture.md). Write both up in more detail when steps 1 and 2 have reported.

## Video review

The first three tasks are ready. The rest wait for a step. `review/` below means `~/git/docs/game/review/`.

| Task | Needs | Question |
| --- | --- | --- |
| Reference tally | Nothing | In the match windows listed in [animation](animation.md#video-references), tally every stroke by the near player. Is the player still travelling at contact? How many steps follow contact before they turn back? Is there a split step at the opponent's hit, and is the player moving during it? Roughly how far did they run, and in which direction? |
| Reviewer check | The reel in `review/reviewer-check/`, ready | Find the faults in a reel of capture takes. Some clips are untouched. Others have a hard cut, a sliding foot or a change of speed added on purpose |
| Step 1 | The two films in `review/step-1/`, ready | Where do the feet slide, float or fall behind the body in each film? Which film looks more like the match footage? |
| Step 2 | The reel and replay in `review/step-2/`, ready | Which clips are stitched, and at what times are the joins? Where does the replay look least like a person? |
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

`./launch.command capture film reel.opt` saves one MP4 for each take in a capture file. [review_reel.py](../unreal-prototype/Scripts/review_reel.py) builds the reviewer check: ten clips of 3.5 s, six with a planted fault and four untouched.

## Recording a player

The recordings have no racket, opponent, volleys or short balls, and little backward movement. A session with one good player closes those gaps. Finding a player takes time, so arrange a ten-minute trial now and let the list from step 2 decide what to record. Until then the priority is short backward and small sideways steps, then wide balls under pressure.
