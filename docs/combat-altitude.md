# Combat altitude offset

`config/combat-altitude.cfg` contains `combatAltitudeOffset`. The coordinate
baseline is `1.7` world units; the current setting is read once at startup.
Restart the game after
changing it; restarting a level does not reload this value.

The `heightReference relative` marker in the battlefield and first-person
scene files, `enemy-combat.cfg`, and `boss-combat.cfg` identifies coordinates
that have not yet received the offset. The loader adds it once when these
files are loaded. Older files without the marker are rejected so an absolute
height cannot accidentally receive the offset twice.

The offset applies to the player eye and body, fists and upper arms, tutorial
and preview targets, airborne enemies and their drop origin, Boss hover and
entrance, airborne projectiles, the generator model and hitbox, generator
explosion and shockwave, and the crystal exit height. Projectiles inherit
their launch altitude from their source; their flight-height limits use the
converted enemy combat band. Distances and speeds, including fist return
height and crystal rise speed, remain unchanged.

The floor, Base, ground contacts, side walls, and energy-shield wall model
remain fixed. The shield wall's collision interval starts at Y=0 and its top
is `12 + (combatAltitudeOffset - 1.7)`. Rocket Punch avoidance uses the same
top. At offset 10, the top is Y=20.3 and the generator center is Y=12.95.
Enemy takeoff duration uses the default-offset travel distance and each type's
configured takeoff speed, so changing the altitude offset changes the distance
traveled but not the number of takeoff ticks. At the default offset,
all world heights match their former values: player eye 5.85, target and Boss
hover 4.55, generator 4.65, enemy
drop origin 37.7, and crystal exit 35.0.

`combat-altitude.cfg` is copied to Debug/Release runtime directories and the
Release package, and its contents contribute to the play-data config hash.
