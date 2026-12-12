# Engine and animation pipeline research

Researched 12 December 2026 against the [web prototype](../web-prototype/) at commit `3da0965`, before net play. The versions, prices and product claims below are a dated research snapshot. Check them again before installing or buying. The [roadmap](roadmap.md) records the current decision.

Nothing here was installed, bought or run. Each claim is official documentation, a named first-hand report, or marked **reasoned** (my inference).

## Recommendation

**Try Unreal Engine 5.9 in a time-boxed proof of concept. Don't commit to a port yet.** Keep the Three.js build as the place where gameplay gets tuned.

- **Why Unreal:** it offers realistic humans, a free motion-captured movement set, motion matching and an official agent connection together. Test whether these help us create original assets before buying anything.
- **Main risk:** this Mac. It has macOS 27.2.1, Xcode 27.2 and 24 GB of memory. Epic's docs recommend Xcode 26.1.1 and 32 GB, and don't list Xcode 27 as supported. Test that first, because it could end the plan in a day.
- **If the Mac fails but Unreal is right:** consider testing on a Windows machine with an RTX card before buying hardware.
- **If Unreal's agent workflow or stability fails:** fall back to Unity 6.7 LTS. Its agent tooling is better than Unreal's. Its path to realistic humans is worse.
- **Not Godot for this game.** It is free and easy for agents to work in, but I found no built-in equivalent to MetaHuman or motion matching.

If the priority were only "easiest engine for Claude to drive", I would pick Unity. Unreal wins because the goal is photorealistic people.

## Current versions

All three engines released a new stable version this week, so expect early bugs.

| Tool | Latest stable | Preview or next |
| --- | --- | --- |
| Unreal | [5.9, 10 Dec 2026](https://forums.unrealengine.com/t/unreal-engine-5-9-released/2880274). Previous: [5.8.4, 20 Oct](https://forums.unrealengine.com/t/5-8-4-hotfix-released/2842775) | [UE6 Early Access targeted for end of 2027](https://www.unrealengine.com/news/the-road-to-ue-6), full release 12–18 months later |
| Unity | [6.7 LTS (6000.7.0f1), 9 Dec 2026](https://unity.com/blog/unity-6.7-lts-is-now-available), [supported to Dec 2028](https://endoflife.date/unity) | [Unity 7, early 2027](https://unity.com/releases/unity-7) |
| Godot | [4.8, 10 Dec 2026](https://godotengine.org/download/archive/) | None found after 4.8 |
| Blender | [5.3.1, 8 Dec 2026; 5.2.5 LTS, 24 Nov](https://www.blender.org/releases/) (read from a search extract; the site blocked direct access) | Not checked |

Unreal 5.9 is young in another way. Epic said its preview had [about a week of development, a shorter QA pass than usual, and was built mainly by AI agents](https://forums.unrealengine.com/t/preview-2-unreal-engine-5-9-preview/2852840). Early replies to the [release thread](https://forums.unrealengine.com/t/unreal-engine-5-9-released/2880274) report rendering bugs.

I still prefer 5.9 over 5.8.4. Its agent connection can [run editor Python directly](https://dev.epicgames.com/documentation/unreal-engine/using-python-with-ai-agents-in-unreal-engine), which 5.8 lacked without an [add-on](https://dev.epicgames.com/community/learning/tutorials/l0R8y/unreal-engine-unreal-mcp-and-claude-code-in-ue-5-8-setup-and-a-python-bridge). Retargeting needs that.

## How well Claude can drive each engine

| | Unreal 5.9 | Unity 6.7 | Godot 4.8 |
| --- | --- | --- | --- |
| Official agent connection | [Unreal MCP](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor), **Experimental** | [Unity CLI 1.0](https://unity.com/the-unity-cli-1.0-is-here), **released 17 Nov 2026** | None found. [Community servers](https://github.com/leftos/godot-mcp) only |
| Claude Code support | Documented, including [inside the editor](https://dev.epicgames.com/documentation/unreal-engine/run-external-ai-agents-in-the-unreal-assistant-panel-in-unreal-engine) on your own account | Official plugin. Commands stay compatible across 1.x | Third party |
| Scripting | C++, Blueprint, editor Python | C#, plus [live C# evaluation](https://unity.com/resources/unity-pipeline-cli-technical-walkthrough) | GDScript, C# |
| Tests and screenshots | Automation tests, viewport screenshots, [screenshot comparison](https://dev.epicgames.com/documentation/unreal-engine/screenshot-comparison-tool-in-unreal-engine) | Edit and Play mode tests, Game view capture | Headless runs; screenshots through community tools |
| Files Claude can read as text | C++ and config. [Blueprints and assets are binary](https://ludusengine.com/blog/claude-code-for-unreal-engine) | C#, and scenes when saved as text | Scripts and scenes |
| Extra cost for agent access | None | None. The CLI is [free and separate from Unity AI](https://docs.unity.com/en-us/unity-cli/replace-mcp-server-unity-cli) | None |

Unity's older in-editor MCP server is [deprecated](https://docs.unity.com/en-us/unity-cli/replace-mcp-server-unity-cli). Ignore guides that say you need a $10 a month Unity AI plan to connect Claude.

### What people report

- **Unreal 5.9 preview, solo developer, four days:** Claude wrote the C++, built levels, drove automated play sessions, profiled the game and [batch-retargeted animations with a Python script](https://viclow.itch.io/dust-and-thunder/devlog/1782080/dust-thunder-the-full-dev-log-one-human-claude-code-in-unreal-59-epic-ai-megajam-2026). The log also records editor crashes, a Blueprint fix lost on restart and a 100× bone-scale import bug. It was on Windows with an RTX 4070 Ti, and the developer dropped MetaHumans.
- **Unreal 5.8.4, designer with no C++:** finished a playable game, but [couldn't reliably create IK rigs or retargeters through the agent tools](https://player.gg/curators/mikeyoflegend/posts/four-days-unreal-engine-and-a-little-help-from-ai). The agent couldn't judge whether timing felt good or a scene looked right.
- **Unity CLI 1.0 on Windows:** a small scene task [finished in both runs, in 13 turns and under two minutes each](https://vervecode.dev/en/unity/mcp/).

These are small samples. I found no first-hand report of Claude building a realistic sports game in any engine, or driving Unreal 5.9 on an M6 Mac.

## The Mac problem

The development Mac has an Apple M6 with 24 GB, macOS 27.2.1 and Xcode 27.2.

| Issue | Evidence | Effect |
| --- | --- | --- |
| Xcode version | Epic lists [26.1.1 recommended and says 26.4 is not compatible](https://dev.epicgames.com/documentation/unreal-engine/macos-development-requirements-for-unreal-engine). An Epic engineer says [26.6 works on macOS 27 from the command line](https://forums.unrealengine.com/t/ue5-8-unable-to-build-game-on-macos-27/2746676) | Epic's own sources conflict. Test Xcode 27.2, then 26.6 installed beside it |
| Packaging on macOS 27 | Game builds failed while editor builds worked. Epic marked it [fixed for 5.8.4](https://forums.unrealengine.com/t/ue5-8-unable-to-build-game-on-macos-27/2746676) | The 5.9 notes don't mention the fix. Verify it |
| Memory | Unreal on Mac: [16 GB minimum, 32 GB recommended](https://dev.epicgames.com/documentation/unreal-engine/macos-development-requirements-for-unreal-engine). MetaHuman Creator: [32 GB and an M2 Ultra or better](https://dev.epicgames.com/documentation/metahuman/hardware-requirements) | 24 GB may run the game but struggle when building characters |
| Rendering | Nanite and virtual shadow maps are [beta on Mac; hardware ray tracing is experimental](https://dev.epicgames.com/documentation/unreal-engine/macos-development-requirements-for-unreal-engine) | Use software Lumen. A court needs little Nanite |
| Open Mac bugs | [Memory leak per frame](https://forums.unrealengine.com/t/metal-mac-fmetalviewport-presentdrawlayers-retains-localdrawable-and-never-releases-it-one-cametaldrawable-leaked-per-presented-frame/2845988) and [long GPU stalls](https://forums.unrealengine.com/t/mac-metal-gpu-memory-taken-out-of-residency-mid-game-every-pass-slows-5-10x-for-30-120-s-per-encoder-residency-metalcommandencoder-residency-caching-broken/2874692) reported on 5.8 | Status in 5.9 unknown. The stalls were in a 4K open world |
| Video motion capture | Epic's free markerless tool is [Windows only](https://dev.epicgames.com/documentation/metahuman/hardware-requirements) | Use a cloud service instead |

Downgrading macOS is probably not an option: an M6 Mac mini owner says [27 is the earliest version their Mac supports](https://forums.unrealengine.com/t/when-unreal-engine-supports-xcode-27/2838455).

Unity asks far less of the Mac: [M1 or later, 8 GB, and Xcode only for some builds](https://docs.unity3d.com/6000.7/Documentation/Manual/system-requirements.html). I found no explicit statement that 6.7 supports macOS 27.

**Windows escape route:** Shadow rents RTX PCs at [about $38 to $55 a month](https://vpzzo.com/blog/best-cloud-gpu-workstations-2026) (third-party listing, not confirmed with Shadow). Streaming adds input delay, so use it to build and judge timing on a local build.

## Realism: people and rendering

- **Unreal:** MetaHuman Creator [runs on Mac](https://metahuman.com/releases/metahuman-5-7-is-now-available) and is included in the engine licence. Rigging a character [needs an internet connection](https://www.metahuman.com/ai-info) and an Epic sign-in. A [sign-in bug](https://forums.unrealengine.com/t/2860949) was reported in 5.8.4.
- **Unity:** its high-end renderer, HDRP, is [deprecated in Unity 7 and removed after the first Unity 7 LTS](https://discussions.unity.com/t/the-path-to-a-single-render-pipeline-in-unity-7/1737908), though supported until at least the end of 2029. Unity says its replacement, URP, will surpass HDRP. That is a promise; users in the same thread note that skin scattering isn't on the plan.
- **MetaHumans in Unity:** [the licence allows it](https://www.metahuman.com/license), but you still create them in Unreal. [MHBridge](https://gameassetdeals.com/asset/403996/mhbridge-importer) imports them for $79.99, and its own docs say the [Mac editor and Apple silicon are not yet validated](https://github.com/seagullforge/MHBridge-Docs).
- **Godot:** gained [inverse kinematics in 4.6](https://godotengine.org/releases/4.6) and [texture streaming in 4.8](https://godotengine.org/releases/4.8/). Characters, skin and hair would be our job.

## Tennis animation

### What the prototype demands

These come from the code and are the hardest part of the port.

- **Braking is faster than a person can manage.** `accelerate()` uses 22 m/s² to speed up and 30 m/s² to stop, so a player halts from 6.4 m/s in about 0.2 s. With shoe grip around 1, the limit is roughly 10 m/s². Real motion capture will slide, or the controls must soften. (**Reasoned**)
- **Swings are short and variable.** The ideal release is 140 ms before contact, and valid releases run from about 300 ms before contact to the moment the ball arrives. One fixed swing clip can't fit.
- **The simulation must stay in charge.** Animation should meet the ball the simulation predicts, never decide the hit.

### How to build it in Unreal

1. **Movement:** [motion matching](https://dev.epicgames.com/documentation/unreal-engine/motion-matching-in-unreal-engine) picks the best captured pose for the current movement. Start with Epic's free [Game Animation Sample](https://dev.epicgames.com/documentation/unreal-engine/game-animation-sample-project-in-unreal-engine), which launched with [over 500 clips](https://www.unrealengine.com/blog/game-animation-sample), then add tennis footwork.
2. **Feet:** use the sample's leg IK and [pose warping](https://dev.epicgames.com/documentation/unreal-engine/pose-warping-in-unreal-engine) to match stride to speed.
3. **Retargeting:** script the [IK rigs](https://dev.epicgames.com/documentation/unreal-engine/using-python-to-create-and-edit-ik-rigs-in-unreal-engine) and [retargeters](https://dev.epicgames.com/documentation/unreal-engine/using-python-to-create-and-edit-ik-retargeter-assets-in-unreal-engine) in Python, so Claude can repeat them.
4. **Racket to ball:** choose a clip by side, height and reach. Stretch time so its contact frame lands on the simulated contact. Use [motion warping](https://dev.epicgames.com/documentation/unreal-engine/motion-warping-in-unreal-engine) for body position, then a small arm correction to put the strings on the ball. If the correction is large, the clip is wrong. (**Reasoned**)

Avoid the new Unreal Animation Framework for now. It is [Experimental](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes).

### Assets to consider

Fab prices were read on 12 December, before tax. Fab's Personal tier is for buyers [under $100,000 revenue](https://dev.epicgames.com/documentation/fab/licenses-and-pricing-in-fab).

| Asset | What you get | Price | Watch for |
| --- | --- | --- | --- |
| [Tenniswoman, Motion Cast](https://www.fab.com/listings/674ab5f5-2f80-4b7a-b01a-916d68bc080e) | 166 clips: 42 shots, 27 runs, 11 run-and-hit, 20 movement loops. UE5 FBX included | £34.79 personal, £104.39 professional | **Best first buy.** One performer, 30 fps, one rating |
| [Tennis Shots, effigy](https://www.fab.com/listings/78060d27-657b-413d-b442-73f8d18cab75) | 19 optical mocap clips by a coach | £65.72 | No IK bones; rated 3/5 by one person |
| [18 Tennis Mocap, Tomasi](https://renderhub.com/tomasi-studios/18-tennis-motion-capture-animations) | Serves, volleys, solo practice strokes, spectators | $14.50 | Few usable rally strokes |
| [Player Motion tennis](https://playermotion.games/packages/tennis) | 525 clips; 50-clip starter is $58 | $389 | Pages I read don't say it is motion capture. Try the free clips first |
| [MetaHuman tennis outfit, female](https://www.fab.com/listings/b8fe6e8c-b1d1-4616-a0f3-416be9a30eab) | Polo, shorts, shoes, hair | £42.52 personal | No ratings. I found no male equivalent |

At 30 fps a racket head moving 30 m/s travels a metre between frames, so contact poses will need cleanup. (**Reasoned**)

**Check the AI terms before buying.** Every Fab tennis listing above is marked "Allows usage with AI: No". The [Fab terms](https://www.fab.com/terms-of-service) bar using such content "as inputs to Generative AI Programs". A [copy of the Fab EULA](https://wiki.licenseware.io/catalog/rules/epic-games-noai-fab-content-may-not-be-used-in-generative-ai-datasets-or-training/) says "training inputs", which is narrower. Scripts that import the files look fine, but showing Claude screenshots of the animation is a grey area. Ask the seller or Fab. The Game Animation Sample carries the same flag.

### Capturing our own strokes

| Option | Cost | Notes |
| --- | --- | --- |
| [Rokoko Vision](https://rokoko.com/pricing) | Free for 30 s a month; 600 s from $10 a month billed yearly | Single-camera video to FBX |
| [Move One](https://docs.move.ai/knowledge/move-one-pricing) | $18 a month for 60 credits, plus VAT | 60 s on the older model, 30 s on the newer |
| Epic Markerless | Free | Beta, Windows only, one performer, static camera |
| [GaiA with Kimodo](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes) in Unreal 5.9 | Free | Experimental text-to-motion, [tested on NVIDIA cards](https://github.com/nv-tlabs/kimodo). A [third-party guide](https://doppingcastle.com/en/unreal-engine-5-9-preview-kimodo) says swings like baseball's come out badly |

None of these is documented as tracking a racket, so attach it to the hand and correct the wrist. For capture, film a consenting player whose movement fits the intended style.

NVIDIA's [tennis research code](https://github.com/nv-tlabs/vid2player3d) isn't a shortcut: its trained models are unavailable because of footage licensing.

## Blender's role

Use Blender as a workshop, not the place where the game is assembled: rackets, court parts, clip cleanup, scale fixes and batch export by script.

- **Claude connection:** Blender's own [MCP server](https://www.blender.org/lab/mcp-server/) is free and needs Blender 5.1 or newer. It runs generated code without safeguards, so keep it away from private files.
- **Version:** 5.2 LTS is the safer choice. I saw nothing in the [5.3 animation notes](https://developer.blender.org/docs/release_notes/5.3/animation_rigging/) that we need.
- **Alternative for fixing swings:** [Cascadeur](https://cascadeur.com/plans), physics-assisted animation, $96 a year under $100,000 revenue. Buy it only if cleanup becomes the bottleneck, because James or an animator would have to operate it.

## Licence costs

| Tool | Cost for this project |
| --- | --- |
| Unreal | Free, then [5% of a game's lifetime revenue above $1M](https://www.unrealengine.com/license). [AI agents don't need their own seat](https://www.unrealengine.com/news/whats-changing-in-the-unreal-engine-eula-with-5-9) |
| Unity | [Free under $200K revenue and funding](https://unity.com/products/pricing-updates), then [$2,310 a year per seat](https://unity.com/products) |
| Godot, Blender | Free. Godot is [MIT licensed](https://godotengine.org/license/) |
| Claude | The existing subscription. Both engines use your own Claude Code sign-in |

Start with original assets. If we need commercial motion, the listed pack would cost about £35, or about £80 with the outfit. No purchases are planned yet.

## What James would still have to do

- Create or sign in to an Epic account, accept licences and install the engine and Xcode components.
- Approve purchases, plugin prompts and macOS security dialogs.
- Choose the look of each player. Expect some hands-on time in MetaHuman Creator.
- Turn off model training in Claude's privacy settings before connecting it to the project. Epic makes the user [responsible for keeping engine data out of training](https://dev.epicgames.com/community/learning/tutorials/l0R8y/unreal-engine-unreal-mcp-and-claude-code-in-ue-5-8-setup-and-a-python-bridge).
- Playtest. Agents can measure foot slide and contact error, but not whether a shot feels good.

## Proof of concept

**One court, one controllable player, one forehand, one returned ball, and a stand-in opponent for the performance test.** No menus, scoring, crowd or second stroke. Stop at the first failed gate. The thresholds are my proposals, not industry standards.

| Gate | Time | Pass | Fail |
| --- | --- | --- | --- |
| 1. Toolchain on this Mac | 1 day | A blank C++ project compiles, packages and launches. Claude connects, edits, runs a test and reads a screenshot. The editor survives an hour | Not working after trying Xcode 27.2, then 26.6. Move to Windows |
| 2. Same physics | 1–2 days | `court.ts` and `rally.ts` at a pinned commit, ported to C++. Recorded shots match within 1 mm and tests run without the editor window | Results drift and the cause can't be found |
| 3. Forehand | 3–4 days | Over 100 recorded shots: strings within 3 cm of the ball on 95%, planted feet slide under 2 cm, no visible pops | Needs constant hand-fixing, or only works if the simulation changes the hit |
| 4. Look and speed | 1–2 days | Two MetaHumans on a lit court at 1080p, 60 fps for 10 minutes, without heavy memory swapping. James says it looks like a person playing tennis | Under 45 fps after reasonable tuning, or James isn't convinced |
| 5. Working without James | 1 day | 8 of 10 small changes finished, tested and shown in screenshots without James opening the editor. Typical change under 5 minutes | Fewer than 6 of 10, or repeated lost work |

A result between pass and fail is James's call. Budget about two weeks in total.

**Commit to the port only if all five pass and James prefers playing it to the browser version.** If gates 3 or 5 fail because of Unreal's tools, repeat gates 2, 3 and 5 in Unity. If gate 3 fails because the motion itself is poor, changing engine won't help: get better capture or soften the movement.

### Protecting the work either way

- Record reference shots from the TypeScript simulation now. They let any engine prove that it matches.
- Keep game rules in C++ and tuning values in text files. Use Blueprint only where animation needs it. Epic is [moving gameplay programming to Verse in UE6](https://www.unrealengine.com/news/the-road-to-ue-6).
- Keep the Unreal experiment in `unreal-prototype/` alongside `web-prototype/` in this repository. Assess Git LFS before adding large binary assets.
- Keep Unreal's agent server on this machine only. It has [no authentication](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor).

## Gaps

- No frame rates found for Unreal 5.8 or 5.9 on a base M6, or for two MetaHumans on any recent base Mac chip.
- No confirmation from Epic that 5.9 supports Xcode 27 or macOS 27.
- Asset quality is judged from listings. I didn't watch the preview videos.
- Fab's AI wording conflicts between documents, and I couldn't open the current EULA directly.
- Community sources disagree on whether the Game Animation Sample may be used outside Unreal. Assume it may not.
- No male MetaHuman tennis outfit or commercial tennis capture above 30 fps found.
- The prototype moved on during this research: `382d751` added net play, volleys and overheads, which this doc doesn't cover. Pin a commit before recording reference shots.
