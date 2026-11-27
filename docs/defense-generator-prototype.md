# Defense generator and Base defense flow

This is an intentional SDL gameplay change. The KamataEngine original remains
unchanged.

## Layout

- The energy wall is at `z = -16` and covers `x = -24..24`. Its collision
  height runs from `y = 0` to `12 + (combatAltitudeOffset - 1.7)`.
- The generator uses the `Target` model and a radius-1.25 hit sphere centered at
  `(0, 4.65, -16)`.
- The Base is centered at `(0, 0, -31)` and uses a radius-14 collision sphere.
  Its front reaches `z = -17`.
- The rear floor and side walls meet the back wall at `z = -47`, two units
  behind the Base. Projectiles can travel to this boundary. Units still use
  `z = -24` as their rear movement limit after the energy wall disappears.

## Defense states

1. `ShieldActive`: enemy projectiles can damage only the small generator sphere.
   The shipping configuration gives the generator 14 HP in every mode.
2. `ShieldFading`: generator destruction immediately removes its model and starts
   a one-second wall fade. The Base is protected during this fade.
3. `BaseExposed`: the wall is gone, the movement boundary opens to `z = -24`,
   and the Base has 1 HP. The next projectile collision destroys it.

Practice mode keeps running after Base destruction. Regular battles enter
`GameOver`.

## Projectile and fist behavior

- Airborne Base-Attack Missiles retarget the Base as soon as the generator is
  destroyed. New BAMs also use the current defense target.
- Straight and weaving projectiles keep their existing trajectory. Crystal
  Spike and Crystal Cube use the current defense target only when launched.
- While the wall is active or fading, an ordinary Rocket Punch treats the whole
  energy-wall plane as an avoidance obstacle. After the fade, it avoids only the
  Base sphere. A fist still flying when the wall disappears recalculates its
  remaining route; a fist already returning keeps returning.
- Ultimate behavior is unchanged.

## Presentation

- The HUD always shows combined `BASE HP`: 15/15 in every mode by default.
  Fourteen cells represent the generator; the leftmost cell represents
  the Base. Once the generator breaks, only that leftmost cell remains red.
  `SHIELD FAILURE` remains visible during the protected one-second fade.
  The persistent `BASE EXPOSED` label overlaps the top of the centered bar;
  the central warning panel uses 0.45 opacity.
- F9 hitbox display uses the simulation generator and Base spheres rather than
  duplicated display values.

## Verification and lifecycle fixes (2026-10-19)

- Rebuilt the main executable and all 27 test executables in both Debug and
  Release. All 27 CTest cases passed in each configuration.
- Added failing regressions for two integration defects, then fixed them:
  practice collision overlays now include the active defense target; clearing a
  scene restores the configured wall and generator models after destruction.
- A new flow phase explicitly restores the protected movement boundary and
  Rocket Punch wall avoidance, including re-entering Tutorial after Ending.
- The defense test covers generator destruction, airborne BAM retargeting,
  protected fading, Base exposure, practice continuation and reset. The battle
  retry test now requires actual generator and Base destruction while the
  player remains alive before accepting Game Over.
- The presentation regression reuses one presenter across destruction,
  Tutorial and battle reset. It checks restored wall opacity/transparency and
  generator visibility, rather than only constructing a fresh scene.
- Debug GPU startup checks passed for full game, both first-person previews,
  and all six battle previews. Startup checks do not prove full playthrough
  appearance or balance.
- Existing Boss input-driven Clear replays use 20 generator HP because their
  scripted controller does not intercept crystals. Shipping Boss settings use
  10 HP. These replay results demonstrate attack/flow execution and frame-rate
  consistency; they are not a default-settings defense-balance verdict.
- Release full-game replay used unmodified shipping defense values and three
  practice BAM volleys. The log recorded generator HP reaching zero, Base HP
  reaching zero, practice continuing, and reset restoring generator 10/Base 1.
  `build/defense-exposed-Release.bmp` at tick 2350 was inspected: the front
  energy wall and generator are absent, the Base is exposed, and the HUD reads
  `BASE HP`. The farther rear boundary wall remains visible behind the Base.
- `build/defense-transition-1500.bmp` shows the active wall with generator HP
  at half; `build/defense-transition-1650.bmp` shows the reset practice HUD.
  Release Boss startup also passed its 30-frame GPU check.
- The unified HUD uses actual HP rather than the previous normalized 0..1000
  display. Practice and Tutorial read their configured generator capacity.
- These captures were inspected at 1280x720. Player assessment of the new
  defense balance and wider aspect ratios remains separate from these checks.

## Combined HUD verification (2026-10-19)

- The 15-cell HUD keeps its original footprint. The Base's single HP occupies
  the leftmost cell; the remaining 14 cells visualize generator HP. The
  displayed value is the sum of actual generator and Base HP.
- `FullGameUiTests` checks Day1/Boss 11/11, Day2 21/21, configured Tutorial
  capacity, partial damage, the leftmost red cell during shield fading and
  exposure, Base 0/11, and practice reset. Debug and Release each passed all
  27 CTest cases after the leftmost-cell change.
- `build/base-hud-left-fading-Debug.bmp` is a 1280x720 GPU capture at the
  protected fade: `BASE HP 1 / 11`, one red cell on the far left, and
  `SHIELD FAILURE`. The Release GPU replay also passed. A later replay frame
  entered a phase transition, so it does not serve as an exposed-Base HUD
  screenshot; the exposed and destroyed states are covered by UI commands.

## Generator shockwave and shield impacts (2026-10-28)

- Generator destruction emits the existing three-stage explosion once, on the
  arena-facing side of the wall. Its fixed-step shockwave grows from the
  generator to radius 80 in 0.4 seconds. Only projectiles already present at
  destruction are marked for wave contact. Each marked projectile continues
  moving and may hit normally before the wave reaches it; contact detonates it
  at the swept impact point, with one explosion feedback event per projectile.
  Projectiles launched afterward are not marked.
- WB, WBB and Crystal Cube detonate without damaging the generator or Base
  when they cross the active or fading shield wall. BAM and Crystal Spike keep
  the generator damage rule. Swept wall collision is resolved before an
  out-of-bounds projectile is discarded, including high-speed crossings.
- The presenter draws the shockwave as a faint additive sphere using the
  existing shield asset. The generator explosion was visually inspected in a
  1280x720 Debug replay. Its flash is visible on the arena side of the wall;
  the faint wave is covered by numerical and presenter-state tests rather than
  claimed as visually matched to the original, which has no such wave.
- Debug and Release builds passed all 28 CTest cases. Debug six battle previews
  and full-game startup passed GPU smoke tests; Release Day1, Day2 and Boss
  previews passed GPU smoke tests. Audio events were tested, but the audible
  mix was not compared by ear in this pass.

## Unified shipping HP and startup timing (2026-10-28)

- Both shipping generator settings are 14 HP; the Base remains 1 HP. The
  earlier 11/11 and 21/21 captures above record historical test states, not
  the current default. Custom configuration values still control the actual
  HP and the HUD follows them.
- Full startup holds `SYSTEM ALL GREEN` for 0.75 seconds and ends at 5.1
  seconds. Quick and Boss startup hold it for 0.35 seconds and end at 1.65
  seconds. The centered two-line final cue retains its previous display time.
  Emergency reboot timing is unchanged.
