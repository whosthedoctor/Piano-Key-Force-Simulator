# Piano Key Force Simulator

Measure the force profile of a real piano key, design a purely mechanical mechanism (cam, spring, lever) that reproduces that force profile, and install it in a fake piano — a keyboard whose keys feel like a real piano without using a real piano action.

## Overview

A piano key doesn't just go down — it has a specific feel. It resists, then lets go (escapement), then bottoms out. This project measures that force profile, then reproduces it with a mechanical mechanism instead of electronics or a real hammer action. No actuators, no motors, no power — just a shaped cam and a spring, designed so the key feels like the real thing.

This is a **specification and research project**. The README is the design document. No hardware has been built yet.

## The Goal

**Phase 1 — Measure:** Press a real piano key with a force sensor and record force vs. key position. Build a force-displacement curve.

**Phase 2 — Design the mechanism:** Convert that force curve into a mechanical mechanism — a cam profile (plus a spring and a lever) — that produces the same force at every point in the key travel, including the sudden drop at let-off.

**Phase 3 — Build the fake piano:** Install the mechanism under the keys of a keyboard shell, so you have a piano that feels like a real piano but contains no real piano action.

## Background: What a Piano Key Feels Like

An acoustic piano key is not a simple spring. The force profile (measured at the front of the key) is:

- **Downweight:** ~50 g (0.49 N) to start the key moving. This is the standard regulation target (48–52 g).
- **Key travel:** ~10 mm at the front of the key.
- **Force rises** as you press, because you're lifting the hammer (the hammer gets heavier as it rises).
- **Let-off (escapement):** About 1–2 mm before the key bottoms out, the hammer is released and flies free to the string. The force **drops suddenly** — this is the "notch" pianists feel.
- **Aftertouch:** After let-off, the force is lower (you're just compressing the felt).
- **Release:** Letting go feels different from pressing (hysteresis) — the key returns via the action spring, not the same force curve.

The force is also **velocity-dependent**: pressing fast feels different from pressing slow, because you're accelerating the hammer mass (inertia), not just overcoming static force.

## Phase 1 — Measurement Rig

| Part | Purpose | Example |
|------|---------|---------|
| Load cell (1 kg) | Measure force pressing the key | Beam-type strain gauge load cell |
| HX711 amplifier | Read the load cell | HX711 breakout board |
| Displacement sensor | Measure key position | Linear potentiometer, or VL53L0X ToF sensor |
| Microcontroller | Log force + position | ESP32 or Arduino |
| Linear stage or lever | Press the key at a controlled speed | Manual lever, or a stepper-driven stage |

The load cell presses on the key (at the front, where a finger would press). The displacement sensor tracks how far the key has moved. The microcontroller logs force and position together, at 100 Hz or faster, to build the force-displacement curve.

**Cost (Phase 1):** ~$20–30 in parts (load cell + HX711 ~$8, ESP32 ~$5, displacement sensor ~$5–15).

The electronics exist only in Phase 1 (measurement). The simulation mechanism itself is purely mechanical — no electronics, no power.

## Phase 2 — The Mechanical Mechanism

### The Core Idea: A Cam

A cam is a shaped track (or a shaped disk). A follower — a roller or pin, pushed by a spring — rides on the cam. As the key moves, the follower moves along the cam, and the force the user feels depends on the cam's shape:

- Where the cam is **steep**, the spring compresses quickly, and the force is **high**.
- Where the cam is **flat**, the spring barely compresses, and the force is **low**.
- Where the cam has a **sudden step down**, the spring suddenly extends, and the force **drops sharply** — this is how you simulate let-off.

By shaping the cam correctly, you can reproduce any force-displacement curve. The cam profile is derived from the measured curve: the work the user does (force × displacement) equals the work done compressing the spring, and the cam shape controls how the spring compresses as the key moves.

### The Mechanism

- The key pivots on a balance rail, like a real piano key.
- Under the back of the key (or under the middle), a lever connects the key to a follower.
- The follower rides on the cam, which is fixed to the frame.
- A spring pushes the follower against the cam.
- As you press the key, the lever moves the follower along the cam, and the spring resistance (shaped by the cam) is what you feel.

### A Compliant Mechanism

The final product is a **mechanical linkage** — key → lever → follower → cam → spring — and it is specifically a **compliant mechanism**. That means the motion and force don't come from rigid parts pivoting on pins alone; they come from a flexible element deforming. Here the spring is the compliant element: it stores energy as it compresses and returns it as force at the key. The cam's job is to program *how* the spring deforms at each key position, which is what sets the force you feel. A rigid linkage would only transmit motion; the compliance is what creates the force profile. The spring is the mechanism, not just a return spring — the whole feel is encoded in how it flexes against the cam.

### The Let-Off (Escapement)

The sudden force drop at let-off is the hardest part to reproduce mechanically. Two options:

1. **A step in the cam:** The cam profile has a sharp drop at the let-off point. The follower falls off the step, the spring suddenly extends, and the force drops. This is simple but the drop may feel too abrupt or too gradual depending on the step shape.
2. **A release lever:** A small lever that holds the follower in place until the key reaches the let-off point, then slips off a ledge (like a real piano jack slipping off the hammer). This gives a crisper let-off but adds a moving part.

### Designing the Cam

1. Take the measured force-displacement curve (Phase 1).
2. Choose a spring (stiffness k) and a lever ratio.
3. Compute the cam profile: at each key position, the cam radius must be such that the spring compression produces the target force (through the lever ratio).
4. 3D print the cam (or cut it from a flat plate).
5. Install it, press the key, measure the actual force profile (using the same load cell rig from Phase 1), and compare to the target.
6. Iterate: adjust the cam shape where the measured force is too high or too low.

This is a standard cam design problem, and the iteration loop (print → test → adjust) is fast because the cam is a small 3D-printed part.

**Cost (Phase 2):** ~$10–20 (springs, 3D-printed cam and lever, hardware). No electronics.

## Phase 3 — The Fake Piano

A keyboard shell with keys that pivot like piano keys, each key connected to its own copy of the mechanism (cam + spring + lever). The keys can be:

- 3D-printed (PLA or PETG), shaped like piano keys.
- Or wooden keys, if you want a more realistic feel and weight.

The frame holds the keys on a balance rail and the cams on a fixed rail. Each key is independent (its own cam, spring, and lever), so each key can have its own force profile — or they can all share the same cam shape for simplicity.

The "fake piano" produces no sound on its own. It's a feel simulator — a keyboard that feels like a piano. Sound would come from a separate source (a MIDI controller, a speaker, or a synth) triggered by key position sensors, but that's outside this project's scope. This project is about the feel, not the sound.

**Cost (Phase 3):** Depends on how many keys. A single-key prototype is ~$20 in materials. A full 88-key fake piano would be ~$200–400 in 3D printing and hardware (mostly the cost of 88 cams, springs, and keys).

## Feasibility Analysis

### What's Easy

- **Measuring the force profile (Phase 1).** A load cell + HX711 + ESP32 is a standard, well-documented setup. The parts are cheap and the code is straightforward. You can get a clean force-displacement curve in an afternoon.
- **The cam concept.** Cams that produce a specific force profile are a well-understood mechanical design technique. The math (converting a force curve to a cam profile) is straightforward.
- **Cost.** The mechanism is cheap — 3D-printed parts, a spring, and hardware. No electronics, no power, no actuators.

### What's Hard

- **The let-off.** Reproducing the sudden force drop crisply is the hardest part. A cam step can do it, but tuning the step shape so it feels like a real escapement (not too abrupt, not too mushy) takes iteration. A release lever gives a crisper feel but adds complexity.
- **Inertia.** A real piano key has a hammer with mass. When you press fast, you feel the hammer's inertia (it resists acceleration). A cam + spring is a quasi-static mechanism — the force depends on position, not velocity. It cannot reproduce the inertial feel of a fast press. The static force profile (slow press) will be accurate; the dynamic feel (fast press) will be approximate. This is a fundamental limitation of any mechanism that doesn't have a moving mass like a hammer.
- **Friction and backlash.** The follower must slide smoothly on the cam, and the lever must not have play. If the mechanism is sticky or loose, the user feels the friction/backlash instead of the programmed force profile. Good 3D printing tolerances and a roller follower (instead of a sliding pin) help.
- **Consistency across keys.** If you build 88 keys, each cam must be identical (or each key's force profile will differ). 3D printing 88 identical cams is doable but requires good print quality control.

### Cost

- Phase 1 (measurement): ~$20–30.
- Phase 2 (mechanism, single key): ~$10–20.
- Phase 3 (fake piano, 88 keys): ~$200–400.
- Total for a single-key prototype: under $50.

### Verdict

**Feasible as a mechanical engineering project.** Phase 1 (measurement) is straightforward. Phase 2 (cam design) is a real design challenge but doable — the iteration loop is fast because the cam is a small 3D-printed part. The static force profile will be accurate; the dynamic/inertial feel will be approximate (no hammer mass). It's a good project for learning cam design, mechanical linkages, and the physics of piano actions. It's not a replacement for a real piano action, but it demonstrates the principle and produces a keyboard that feels remarkably like a piano for slow to moderate playing.

## How Manufacturers Develop Electronic Piano Actions

Manufacturers (Yamaha, Roland, Kawai, Casio) do **not** use cams or actuators. They use **mechanical hammer actions**.

### What They Build

- **Graded hammer action:** A real hammer (a weighted lever) pivots when you press the key. The hammer weight increases from treble to bass (like a real piano — bass hammers are heavier). The resistance you feel is the hammer's weight and inertia, not a cam or a spring.
- **Escapement:** A mechanical "let-off" notch. As the key approaches the bottom, a jack slips off the hammer, and the hammer flies free. This is a real mechanical escapement, not a cam step. You feel a distinct notch.
- **Triple sensor:** Sensors (optical or contact) detect the key position at three points: start, let-off, and bottom. This measures velocity (for loudness) and aftertouch (for expression).
- **Materials:** High-end actions use wooden keys and real hammers (Kawai Grand Feel, Yamaha GrandTouch). Mid-range use plastic keys with weighted hammers.

### Why They Don't Use Cams

1. **Inertia.** A hammer provides the correct *inertial* feel — the mass of the hammer accelerating as you press. A cam + spring cannot reproduce this (the force depends on position, not acceleration). Pianists can tell the difference, especially when playing fast.
2. **Simplicity.** A hammer is a single pivoting lever with a weight. It's simpler to manufacture and more robust than a cam + follower + spring + lever.
3. **The force profile emerges for free.** If you build a hammer with the right mass and geometry, you get the right force profile automatically. With a cam, you have to design the profile explicitly, which is extra work.
4. **Tradition and feel.** Pianists expect a hammer action. A cam action would feel subtly different (no inertia), and manufacturers optimize for the feel pianists recognize.

### The Key Insight

Manufacturers replicate the **mechanics of a real piano** (hammer, lever, escapement), not the **force profile**. The force profile *emerges* from the hammer's mass and geometry. This project does the opposite: it measures the force profile and reproduces it with a cam, without a hammer. That's a different mechanical approach — it's cheaper and more flexible (you can change the feel by swapping the cam), but it can't reproduce the hammer's inertia.

## Why This Project Is Worth Doing

- **Learn cam design:** Cams are used everywhere in mechanical engineering (engines, printers, manufacturing machines). Designing a cam to produce a specific force profile is a practical, hands-on way to learn it.
- **Understand piano actions:** Measuring a real piano key and designing a mechanism to match it teaches you more about the physics than reading about it.
- **A swappable feel:** The cam approach can simulate *any* keyboard feel by swapping the cam — piano, organ (constant force, no let-off), harpsichord (light, plucky), synth (very light). A hammer action can only feel like a piano. One physical keyboard that can feel like any instrument is the long-term promise.

## Project Status

**Spec only.** This README is the design document. No hardware has been built, no code has been written, no measurements have been taken.

## Getting Started (If You Want to Build It)

1. **Phase 1:** Build the measurement rig. Get a clean force-displacement curve from a real piano key.
2. **Phase 2:** Design the cam. Start with a single key. 3D print the cam, test it with the load cell rig, and iterate until the force profile matches.
3. **Phase 3:** Build the keyboard. Scale up to more keys, reusing the cam design.

## License

MIT
