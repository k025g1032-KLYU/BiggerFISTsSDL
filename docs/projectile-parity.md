# Enemy projectile parity

Reference: the original application's `Game/EnemyProjectile.cpp`,
`Game/ProjectileManager.cpp`, `Game/Bomber.cpp`, `Game/Boss.cpp`, and
`Game/CombatColors.h`. The original project is read-only.

| Projectile | Launch and flight | Model direction and color | Target interaction |
| --- | --- | --- | --- |
| Base-Attack Missile (BAM) | Launches along -Z at its spawn height. At the deployment boundary, turns over 0.15 seconds toward a captured defense-line X/Z position, then flies straight. | Faces horizontal flight direction; white body, flame tail. | Swept collision with player or defense generator. |
| Weaving Bomb (WB) | Launches along -Z at Bomber height. Its center oscillates sideways with the Bomber's launch phase; successive shots alternate phase by pi. | Spins on all three axes; white body. | Can miss the smaller generator when launched from an outer lane. |
| Boss Spike crystal | Halo crystal rises first, then a separate projectile appears in a fixed remote lane and flies straight toward the defense line at Boss hover height. | Faces horizontal flight direction; projectile tint `(0.92, 0.76, 1)`. | Only an actual swept hit damages the generator. |
| Boss Cube crystal | Uses its own halo slots and remote lane sequence. Flies toward the defense line with lateral sine oscillation. | Spins on all three axes; projectile tint `(0.62, 0.92, 1)`. | Its oscillation can cause a miss. |

All four projectile types keep a horizontal flight direction and a fixed
launch altitude within the original combat-height band. The halo crystals stay
white. Both flying and halo crystal models use the transparent rendering path
because their original textures contain partial alpha.

The defense generator is an intentional SDL gameplay experiment described in
`defense-generator-prototype.md`. Its smaller collision sphere changes which
projectiles hit Base, but it does not change the original projectile steering
rules. Tests cover launch direction, missile turn, lateral motion, remote lane
sequence, collision radius, a center hit, and an outer-lane miss. Exact visual
parity still requires a same-state capture from the current original build.

## Reserved projectile types

The following names are registered in `BattleProjectileType.h`. None has a
spawn site in normal play or practice tests. MAM, SLM, and EB are names only;
`CombatSession` rejects them if passed to its internal spawn function. WBB has
a dormant movement and rendering implementation that reuses WB tuning and its
model, but nothing spawns it yet.

| Code | Name | Intended motion |
| --- | --- | --- |
| MAM | Mech-Attack Missile | A missile aimed at the player mech. Target acquisition and turn timing remain to be specified. |
| SLM | Straight-Line Missile | A missile that keeps its launch direction. |
| WBB | Weaving Base-Attack Bomb | Its future emitter should aim toward the defense generator in 3D at launch, then pass that heading to the shared weaving rule. It currently uses WB speed, radius, weave settings, and model. |
| EB | Evasive Bomb | A bomb that dodges incoming player fists. Detection range, dodge timing, and direction remain to be specified. |

## Shared motion and independent emitters

Each spawned projectile copies one definition containing its flight rule,
speed, radius, and oscillation settings. The definition is assembled from the
existing `projectile-combat.cfg` fields. Render assets, tint, transparency,
rotation, and flame are selected by projectile type, independently of flight.
The type therefore keeps one fixed appearance and one set of tuning values.

Boss Spike has its own definition and shares the straight-line rule with SLM.
Boss Cube has its own definition and shares the weaving rule with WBB. WB also
uses this weaving rule. SLM has no complete definition or spawn site yet;
MAM and EB remain names only. WBB has a definition but no spawn site. A future
WBB emitter must explicitly provide the 3D direction toward the defense
generator. The Boss emitter provides a horizontal direction instead, keeping
the current remote lanes and hover height.

Halo slots, launch timing, remote spawn positions, and reloads remain in the
Boss emitter. A later Boss can emit the same projectile definition without
using a halo. Different speed, radius, or appearance requires a new projectile
type rather than an emitter override.
