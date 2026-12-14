# Animation North Star

*14 December 2026 · Original discussion in full. See [shot preparation and controls](shot-preparation.md) for the gameplay research and playtest proposal.*

---

**Yes, I think we can build a fully featured tennis game around this approach. But I wouldn't build it entirely out of prerecorded animation playback.**

What we've discovered is a much better foundation for the animation engine. We still need to design the relationship between that engine and the gameplay simulation.

I've been thinking about this as an architecture problem, including all the features you've mentioned, and I think there's a way to do it without ending up with an unmanageable number of animations or sacrificing emergent gameplay.

## 1. Separate three fundamentally different problems

I'd design the game around three independent systems.

| System | Responsibility |
|---|---|
| **Tennis simulation** | Ball physics, spin, bounce, court conditions, scoring, tactics and shot outcomes |
| **Player capabilities** | Speed, acceleration, anticipation, technique, strength, balance, fatigue and accuracy |
| **Human movement** | Executing the chosen action through realistic whole-body animation |

The tennis simulation should be capable of producing effectively unlimited situations. The animation engine needs to find believable ways for humans to respond to those situations.

That's where the emergence comes from.

Imagine you hit a heavy topspin forehand deep into your opponent's backhand corner.

- Your opponent recognises it slightly late.
- They have to run backwards and sideways.
- They don't have time to establish a comfortable stance.
- Their available shot options become restricted.
- They produce a defensive, high backhand.
- Their recovery is slow because they're still carrying momentum backwards.
- You recognise the opportunity and approach the net.

We haven't scripted that exchange. It emerges from the interaction between ball physics, positioning, player abilities and available human movements.

That's the game I think we should be building.

## 2. How we avoid needing millions of animations

The obvious concern is combinatorial explosion.

If we created a bespoke animation for every combination of these variables, we'd be in trouble.

- Forehand or backhand
- Five different shot types
- Three levels of power
- Five contact heights
- Five movement directions
- Three balance conditions
- Three skill levels
- Ten different player styles

That's already **67,500 combinations**, before serves, volleys, overheads and other situations.

Instead, we should distinguish between things that fundamentally change human movement and things that can be represented through variation within an existing movement.

| Feature | How I'd implement it |
|---|---|
| Forehand vs backhand | Distinct recorded movements |
| Slice vs topspin | Distinct recorded movements |
| Controlled vs aggressive drive | Distinct movement examples, with intermediate variations |
| 70% vs 75% power | Small changes within the same movement |
| Crosscourt vs down the line | Compatible movement selection and limited orientation adjustments |
| Low vs high contact | Different recorded examples, with intermediate variations |
| Running vs stationary | Distinct recorded movements |
| Beginner vs professional | Different capabilities, movement selection and technique |
| Different heights and builds | Retargeting onto different character proportions |
| Different court surfaces | Ball physics, traction and appropriate movement selection |
| Singles vs doubles | Different positioning, tactics and decision-making |

We'd build a library covering **distinct human movement problems**.

A few hundred carefully chosen movements would be a reasonable initial production target to investigate. I wouldn't claim that number is sufficient for the finished game until we've measured coverage.

## 3. How power and shot control would work

This is particularly important because I agree that a controlled rally ball and an attempted winner should look noticeably different.

Imagine we have five recorded forehands.

| Movement | Characteristics |
|---|---|
| Block | Very short preparation, redirecting incoming pace |
| Controlled | Compact preparation, balanced finish |
| Rally | Normal preparation and weight transfer |
| Attacking | Greater loading and acceleration |
| Maximum effort | Explosive movement, substantial follow-through and recovery cost |

The player holds the shot button, and the game progressively commits to an appropriate movement based on available time, positioning and intended power.

Crucially, you can't decide to hit a maximum-effort winner 100 milliseconds before contact if you've only prepared a compact block.

That introduces a genuinely interesting gameplay mechanic. **Power requires preparation, and preparation requires anticipation.**

We could still vary the precise ball speed, spin and placement continuously within the capabilities of each movement.

There would be a physical reason why hitting a winner from a difficult position is harder.

## 4. How different players and progression would work

I actually think this architecture could make player progression considerably more interesting.

Consider two fictional players facing exactly the same incoming ball.

| | Developing player | Elite player |
|---|---|---|
| Reads the trajectory | Later | Earlier |
| Initial acceleration | Lower | Higher |
| Movement efficiency | More adjustment steps | More direct approach |
| Available preparation | Compact | Full |
| Contact position | Slightly crowded | Comfortable |
| Shot options | Defensive return | Aggressive drive |
| Recovery | Takes longer | Earlier return to readiness |

Both players could draw from much of the same underlying movement library.

Their attributes would influence which movements they can execute, how early they recognise opportunities, how consistently they execute them and what outcomes they can produce.

For more visible progression, we could introduce genuinely different technical animations. A developing player might have less efficient footwork, a less coordinated service motion or a more tentative backhand.

I'd avoid representing poor technique by making individual joints move less accurately. Even a relatively inexperienced player should look like a human with muscles and weight.

For men's and women's tennis, we'd support different proportions, physical capabilities, movement styles and appropriately sourced animation examples. We wouldn't need two separate engines.

## 5. Can this scale to every part of tennis?

I think so, with varying levels of difficulty.

| Feature | Feasibility | Main challenge |
|---|---|---|
| Baseline rallies | High | Continuous movement and recovery |
| Flat, topspin and slice | High | Appropriate racket trajectories |
| Different power levels | High | Preparation and commitment |
| Serves | High | Toss and racket synchronisation |
| Serve returns | High | Very short reaction times |
| Volleys | High | Rapid directional responses |
| Lobs and drop shots | High | Racket technique and disguise |
| Overheads | High | Positioning beneath the ball |
| Individual playing styles | High | Sufficient stylistic motion data |
| Player progression | High | Meaningful capability modelling |
| Doubles | Achievable, more complex | Four-player positioning and coordination |
| Improvised defensive shots | Hardest | Unusual movements outside the library |

Doubles is primarily an additional gameplay and tactical problem. Four players would each use the same underlying movement engine, with additional logic for deciding who takes the ball, covering space, avoiding collisions and reacting to their partner.

The hardest animation problem is probably an unexpected, badly positioned shot that requires an unusual improvisation.

That's also where I think your AI idea becomes particularly valuable.

## 6. AI-generated animation is absolutely worth exploring

Your understanding of what went wrong previously is broadly correct.

Our old engine used real motion capture, but it also independently calculated and adjusted the pelvis, spine, shoulders, elbows, wrists, feet, grip and other parts of the body. Each subsystem was attempting to satisfy its own constraints.

My working hypothesis is that we progressively destroyed some of the coordination contained in the original human movement. The viewer experiment strongly supports that hypothesis, although it doesn't isolate every cause.

What you're proposing is a different use of AI, and one I would actively pursue.

### Use AI as an animation authoring tool

```text
Real human motion capture
           ↓
Identify a missing movement
           ↓
Generate candidate variations using a motion model
           ↓
Evaluate them on our Unreal character
           ↓
Reject anything that feels artificial
           ↓
Add approved movements to the library
           ↓
Use them in gameplay
```

For example, we have a beautiful running forehand followed by a recovery towards the backhand side.

We could ask a motion generation model to preserve the existing forehand, generate a braking movement during recovery and transition into another recorded forehand.

We might generate twenty candidates and retain only one.

The finished animation would be a normal, deterministic asset. We wouldn't need to run a generative AI model during gameplay.

That makes it considerably easier to test, optimise and eventually run on mobile hardware.

### This technology already exists

There are three particularly relevant pieces of research I'd investigate.

| Technology | Why it's interesting for us |
|---|---|
| [NVIDIA Kimodo](https://research.nvidia.com/labs/sil/projects/kimodo/) | Generates 3D movement using text, recorded poses, joint constraints and movement paths. Trained on 700 hours of optical mocap. |
| [CondMDI](https://arxiv.org/abs/2405.11126) | Generates the movement between specified keyframes, potentially useful for connecting existing recordings. |
| [Vid2Player3D](https://cs.stanford.edu/~haotianz/vid2player3d/) | Demonstrates learned tennis movement, physical character control, different spins and extended rallies from broadcast footage. |

None of these establishes that we can automatically generate production-quality tennis animations with precise racket contact. That's something we'd need to test ourselves.

**Kimodo is particularly interesting to me for our next research experiment**, because we could constrain it using movement we already know looks good.

## 7. What about Vid2Player3D itself?

I've looked more closely at their [research paper](https://cs.stanford.edu/~haotianz/vid2player3d/data/tennis_skills_main.pdf).

They've gone considerably further than the original Vid2Player project.

They trained systems that can:

- Move towards simulated incoming balls.
- Choose appropriate swinging movements.
- Hit towards a requested court location.
- Produce topspin or backspin.
- Execute consecutive shots in extended rallies.
- Reproduce broad differences in playing style.

Interestingly, they also encountered problems with wrist accuracy and the non-dominant hand during two-handed strokes.

Their work is evidence that learned human movement and dynamic tennis simulation can coexist.

However, their objective was primarily demonstrating physically simulated tennis skills. Competitive tactics, responsive consumer game controls and the broader experience of playing a tennis game remain separate engineering problems.

I wouldn't adopt their entire architecture immediately. I'd use it as evidence for what's possible and investigate which individual techniques are useful to us.

## 8. The single biggest risk to our approach

It's responsiveness.

If you press left and your character spends another 800 milliseconds finishing an animation, it might look incredibly realistic and feel absolutely terrible to play.

We need to find the balance between responsiveness and physical commitment.

I'd divide movement into three broad categories.

| Phase | Player freedom |
|---|---|
| Ready movement and positioning | Highly responsive |
| Approach and preparation | Responsive within physical limits |
| Committed swing and initial recovery | Increasingly constrained |

Even during committed movement, the game should be accepting your next input and planning your next action.

We should also be willing to use limited procedural techniques where they genuinely help. Small contact adjustments, trajectory alignment, animation transitions and grip constraints are reasonable tools. Unreal's own [Game Animation Sample](https://dev.epicgames.com/documentation/unreal-engine/game-animation-sample-project-in-unreal-engine) demonstrates how motion matching can select recorded movement in response to changing gameplay requirements.

The principle I'd maintain is that the recorded or approved animation remains responsible for the coordination of the whole body.

## 9. I'd slightly change our experimental roadmap

Given your question about whether we can actually build a game, I'd bring interactivity forward.

| Experiment | What we're proving |
|---|---|
| **1. Continuous capture** ✅ | Our character can move convincingly. |
| **2. Racket and ball** | We can establish convincing contact without degrading movement. |
| **3. Interactive branching** | The player can make a decision that changes the upcoming movement in real time. |
| **4. AI motion generation** | We can create missing movement variations that match our visual standard. |
| **5. Playable rally** | Unscripted ball trajectories, player decisions and AI opponents can coexist with natural movement. |
| **6. Free positioning** | The player can move independently and experience meaningful consequences for positioning. |
| **7. Expansion** | Additional strokes, playing styles, capabilities and tactical situations. |

Experiment 3 is the critical one.

I'd build a simple situation where you hit a forehand, begin recovering, and the opponent can genuinely choose to hit either behind you or into the open court.

You have to react.

If you're wrong-footed, you lose time. If you anticipate correctly, you get a better attacking opportunity. If you're extremely late, you might miss entirely.

**If we can make that one interaction feel responsive, physically convincing and genuinely dependent on your decisions, we'll have demonstrated the foundation of a tennis game.**

---

## My overall assessment

I'm considerably more optimistic about this direction than our previous approach.

I would build around four principles:

1. **Simulate the tennis.** Allow the ball and game situations to evolve dynamically.
2. **Capture the human.** Preserve the coordination and weight of real movement.
3. **Generate missing movement offline.** Use AI to expand our animation library under human supervision.
4. **Let physical limitations create gameplay.** Make positioning, anticipation, preparation and commitment matter.

We haven't yet proved that all four work together. That's the remaining technical risk.

But I see no fundamental architectural reason why this couldn't support the complete tennis game you're describing. And I think it offers a much more promising route towards both convincing movement and interesting gameplay than attempting to individually program the biomechanics of a tennis player.
