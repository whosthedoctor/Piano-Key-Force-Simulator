# Piano Key Force Simulator

Measure the force profile of a real piano key, then reproduce that feel with a force actuator and a mechanical linkage.

## Overview

A piano key doesn't just go down — it has a specific feel. It resists, then lets go (escapement), then bottoms out. This project measures that force profile with a load cell and reproduces it with a voice coil actuator, so a key (or a dummy key) feels like a real piano key without needing a real piano action.

This is a **specification and research project**. The README is the design document. No hardware has been built yet.

## The Goal

**Phase 1 — Measure:** Press a real piano key with a force sensor and record force vs. key position. Build a force-displacement curve.

**Phase 2 — Simulate:** Use that curve to drive a force actuator attached to a key. When you press the key, the actuator pushes back with the same force the real piano would, including the let-off drop.

## Background: What a Piano Key Feels Like

An acoustic piano key is not a simple spring. The force profile (measured at the front of the key) is:

- **Downweight:** ~50 g (0.49 N) to start the key moving. This is the standard regulation target (48–52 g).
- **Key travel:** ~10 mm at the front of the key.
- **Force rises** as you press, because you're lifting the hammer (the hammer gets heavier as it rises).
- **Let-off (escapement):** About 1–2 mm before the key bottoms out, the hammer is released and flies free to the string. The force **drops suddenly** — this is the "notch" pianists feel.
- **Aftertouch:** After let-off, the force is lower (you're just compressing the felt).
- **Release:** Letting go feels different from pressing (hysteresis) — the key returns via the action spring, not the same force curve.

The force is also **velocity-dependent**: pressing fast feels different from pressing slow, because you're accelerating the hammer mass (inertia), not just overcoming static force.

## Hardware

### Phase 1 — Measurement Rig

| Part | Purpose | Example |
|------|---------|---------|
| Load cell (1 kg) | Measure force pressing the key | Beam-type strain gauge load cell |
| HX711 amplifier | Read the load cell | HX711 breakout board |
| Displacement sensor | Measure key position | Linear potentiometer, or VL53L0X ToF sensor |
| Microcontroller | Log force + position | ESP32 or Arduino |
| Linear stage or lever | Press the key at a controlled speed | Manual lever, or a stepper-driven stage |

The load cell presses on the key (at the front, where a finger would press). The displacement sensor tracks how far the key has moved. The microcontroller logs force and position together, at 100 Hz or faster, to build the force-displacement curve.

**Cost (Phase 1):** ~$20–30 in parts (load cell + HX711 ~$8, ESP32 ~$5, displacement sensor ~$5–15).

### Phase 2 — Simulation Rig

| Part | Purpose | Example |
|------|---------|---------|
| Voice coil actuator | Apply the programmed force to the key | Voice coil with ~10 mm stroke, ~1 N force |
| Motor driver | Drive the voice coil with controlled current | H-bridge (e.g., DRV8871) |
| Load cell (same as Phase 1) | Feedback — measure the actual force the user feels | Same 1 kg load cell |
| Displacement sensor | Measure key position, to look up the target force | Same sensor as Phase 1 |
| Microcontroller | Run the control loop | ESP32 (fast enough for 1 kHz loop) |
| Power supply | Power the voice coil | 12 V, 2 A |

**Why a voice coil:** A voice coil actuator produces a force proportional to current, can change force in milliseconds (fast enough to simulate let-off), and is **back-drivable** (you can push it, and it moves — it doesn't lock up like a lead screw). This is the same principle used in force-feedback joysticks and haptic devices.

**Why not a servo or solenoid?** A servo with a linkage is slow and has backlash. A solenoid's force varies strongly with position and is hard to control precisely. A lead screw is not back-drivable — you couldn't press the key.

**Cost (Phase 2):** ~$50–100 (voice coil $20–50, driver ~$8, power supply ~$10, plus the sensors from Phase 1).

## Software

### Data Collection (Phase 1)

The microcontroller reads the load cell (via HX711) and the displacement sensor, and logs `(position_mm, force_N)` pairs to a file. Press the key slowly and steadily to get a clean curve, and repeat several times to average out noise.

Output: a force-displacement table (e.g., a CSV file).

### Force Control (Phase 2)

The microcontroller runs a control loop at 1 kHz:

1. Read the current key position (displacement sensor).
2. Look up the target force from the measured curve (interpolate between data points).
3. Read the actual force (load cell).
4. Adjust the voice coil current (via PWM to the motor driver) to make the actual force match the target force.
5. Repeat.

This is a **force-feedback loop**: the load cell measures what the user actually feels, and the controller corrects any error. This compensates for the voice coil's non-linearities and friction in the linkage.

### Mechanical Linkage

The voice coil pushes on the key (or on a lever that pushes the key). The linkage should be:
- **Low friction** (so the user feels the actuator, not the linkage).
- **Low backlash** (so the force changes crisply at let-off).
- **Direct** if possible — the voice coil pushing directly on the underside of the key is simplest.

## Feasibility Analysis

### What's Easy

- **Measuring the force profile (Phase 1).** A load cell + HX711 + ESP32 is a standard, well-documented setup. The parts are cheap and the code is straightforward. You can get a clean force-displacement curve in an afternoon.
- **The concept.** Force-feedback haptics is a well-understood field. The control loop (read position → look up force → drive actuator → measure actual force → correct) is a standard PID loop.

### What's Hard

- **Actuator speed.** The let-off force drop happens in ~10–20 ms. The control loop must detect the position, look up the new (lower) force, and reduce the voice coil current in under ~5 ms, or the let-off will feel mushy instead of crisp. A voice coil can respond this fast, but the control loop must run at 1 kHz or faster, and the code must be efficient (no blocking delays).
- **Back-drivability and friction.** The actuator and linkage must not add noticeable friction. If the linkage is sticky, the user feels the friction, not the programmed force profile. A direct-drive voice coil (pushing straight on the key) minimizes this.
- **Force accuracy.** The voice coil's force depends on current *and* position (the magnetic field is not perfectly uniform). The feedback loop (using the load cell) compensates for this, but the loop must be fast and stable. If the loop is too slow or oscillates, the key will feel buzzy or spongy.
- **Inertia.** A real piano key has a hammer with mass. When you press fast, you feel the hammer's inertia (it resists acceleration). A voice coil can simulate static force, but simulating inertia requires the controller to add a force proportional to acceleration (F = m·a), which requires measuring acceleration (by differentiating position twice — noisy) or estimating it. This is the hardest part to get right. The static force profile (slow press) is easy; the dynamic feel (fast press) is hard.

### Cost

- Phase 1 (measurement): ~$20–30.
- Phase 2 (simulation): ~$50–100.
- Total: under $150 for a single-key prototype.

### Verdict

**Feasible as a learning/research project.** Phase 1 (measurement) is straightforward and will work. Phase 2 (simulation) is doable, but the feel won't be perfect — the static force profile will be accurate, but the dynamic/inertial feel will be approximate. It's a good project for learning haptics, control systems, and the physics of piano actions. It's not a replacement for a real piano action, but it will demonstrate the principle.

## How Manufacturers Develop Electronic Piano Actions

Manufacturers (Yamaha, Roland, Kawai, Casio) do **not** use force actuators. They use **mechanical hammer actions**.

### What They Build

- **Graded hammer action:** A real hammer (a weighted lever) pivots when you press the key. The hammer weight increases from treble to bass (like a real piano — bass hammers are heavier). The resistance you feel is the hammer's weight and inertia, not an actuator.
- **Escapement:** A mechanical "let-off" notch. As the key approaches the bottom, a jack slips off the hammer, and the hammer flies free. This is a real mechanical escapement, not a programmed force drop. You feel a distinct notch.
- **Triple sensor:** Sensors (optical or contact) detect the key position at three points: start, let-off, and bottom. This measures velocity (for loudness) and aftertouch (for expression).
- **Materials:** High-end actions use wooden keys and real hammers (Kawai Grand Feel, Yamaha GrandTouch). Mid-range use plastic keys with weighted hammers.

### Why They Don't Use Actuators

1. **Cost.** A hammer is a piece of molded plastic/metal with a weight. It costs cents. A voice coil actuator + driver + sensors + power supply costs tens of dollars per key. For an 88-key piano, that's thousands of dollars vs. hundreds.
2. **Reliability.** A hammer action is passive — no power, no electronics, no software. It works for decades. An actuator system has 88 motors, 88 drivers, and a control system that can fail.
3. **Feel.** A real hammer provides the correct *inertial* feel — the mass of the hammer accelerating as you press. An actuator can simulate static force, but simulating the hammer's momentum and the way it interacts with the key is much harder. Pianists can tell the difference.
4. **Power.** 88 voice coils drawing current would need a large power supply and would generate heat. A hammer action uses no power.

### The Key Insight

Manufacturers replicate the **mechanics** (hammer, lever, escapement), not the **force profile**. The force profile *emerges* from the mechanics — if you build a hammer with the right mass and geometry, you get the right force profile for free. This is simpler, cheaper, and more reliable than measuring the force and reproducing it with an actuator.

This project does the opposite: it measures the force profile and reproduces it with an actuator, without building the mechanical action. That's a valid approach for a research/haptics project, but it's not how manufacturers build pianos, because the mechanical approach is better for a product.

## Why This Project Is Worth Doing

- **Learn haptics:** Force-feedback control is used in surgical robots, flight simulators, and VR controllers. This is a hands-on way to learn it.
- **Understand piano actions:** Measuring a real piano key teaches you more about the physics than reading about it.
- **Explore an alternative:** The actuator approach could, in principle, simulate *any* keyboard feel (piano, organ, harpsichord, synth) by loading a different force profile — something a mechanical hammer action cannot do. That's the long-term promise: one physical key that can feel like any instrument.

## Project Status

**Spec only.** This README is the design document. No hardware has been built, no code has been written, no measurements have been taken.

## Getting Started (If You Want to Build It)

1. **Phase 1:** Build the measurement rig. Get a clean force-displacement curve from a real piano key.
2. **Phase 2:** Build the simulation rig. Start with a single key and a voice coil. Get the static force profile working first, then work on the dynamic response.
3. **Iterate:** Compare the simulated feel to the real piano. Tune the control loop until the let-off feels crisp.

## License

MIT
