# Physics Lab

A repeatable ball machine for right-handed forehands. The live and programmed swings use the same impact model. There is no opponent.

On Mac, double-click [Play Lab.command](Play%20Lab.command). With Node 24 or newer and pnpm installed you can also run these commands in this folder and open [localhost:5184](http://localhost:5184).

```sh
pnpm install --frozen-lockfile
pnpm dev
```

## First experiment

1. Choose **Set timing** and leave Rally ball, Drive, centre aim, 550 ms preparation and 0 ms release offset selected. Click **Feed ball**. Pin the result in Shot history. The dashed gold path is your reference.
2. Reduce preparation to 100 ms and feed again. Check pace, spin and depth.
3. Restore 550 ms. Click the left arrow under Starting position four times. Feed again. You're now reaching 40 cm farther to the right.
4. Choose **Line up** to restore spacing, then compare −100 ms and +100 ms release. Look at the width and depth of the first bounce.
5. Switch the camera to **Side**. Change your starting depth to meet the same bounce on the rise or fall. Line up only changes lateral spacing unless your depth makes contact impossible.

The solid lime path shows the return. The white ring marks the incoming bounce. The dashed ring by the player shows where to stand and the far ring marks the requested target. An impossible machine trajectory that hits the net disables feeding. Increase topspin, reduce speed or move the bounce deeper.

## Live play

| Keyboard | Standard gamepad | Action |
| --- | --- | --- |
| Enter or R | Y | Restart the identical feed |
| WASD or arrows | Left stick | Move before the feed to change the starting position or chase the ball until you begin preparation |
| Space | A | Hold to prepare and brake, then release in green |
| 1 / 2 / 3 | Bumpers cycle | Drive, topspin or slice |
| G / C / V | | Toggle guides, change camera or cycle playback speed |
| Esc | B | Cancel the current feed |

You can also click or tap the court to position the player. After feeding, hold the court and release in green. Quarter speed gives you four times as long to respond. All recorded times use the simulation clock.

**Auto-repeat** returns to your chosen starting position after each attempt. The lab retains up to 40 shots in memory, including any pinned reference. Changing the ball machine starts a new series. Changing your position, stroke, aim or timing keeps the series. Reloading clears it.

## Reading the results

Spacing measures how far the predicted contact is from the preferred lateral reach. Positive is stretched, negative is crowded. Height is measured at impact. Prep measures the time from pressing the shot button until release. The centre of the release cue is 165 ms before the planned contact. The green band extends 60 ms either side. A negative offset is early. A positive offset is late.

Pace and spin are measured just after impact. Negative spin means backspin. Net clearance includes the ball radius. Depth is measured from the net, with the far baseline at 11.885 m. Width is measured from centre, positive to your right. A ball that bounces on your own side is short.

## Model and limits

[physics.ts](physics.ts) uses metres, seconds, radians and a fixed 240 Hz step. The machine solves the launch pitch for the requested bounce. Gravity, drag and spin act throughout flight. At a bounce, restitution changes the normal velocity and friction reduces slip, exchanging translational and rotational motion.

The player chooses a stroke and a lateral target 9 m beyond the net. The planner estimates a racket face for a centred impact. Less preparation limits swing speed and the adjustment available to the face. Spacing, running speed and contact height constrain the delivered swing. Release timing changes the meeting time, angle and offset on the strings. The impact calculation uses the incoming velocity and spin relative to the moving racket, effective mass at the estimated offset and a tangential impulse. The resulting velocity and spin determine the flight without steering after impact.

The model uses a simplified string bed, a single hard court and an assisted forehand. Preparation, reach, timing compression and racket coefficients are design choices. This is an experiment in feel, not a calibrated prediction of a real player's performance. The player mesh illustrates the swing. It does not detect collisions. The display exaggerates ball size, ends the net trajectory at the tape and marks the first bounce after each attempt.

## Checks

- `pnpm test` covers repeatability, energy loss, impact, placement, timing, footwork and scoring.
- `pnpm build` type-checks and builds the browser version.
- `pnpm smoke` drives local Chrome against the running dev server.
