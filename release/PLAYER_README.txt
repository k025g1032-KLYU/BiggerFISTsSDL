BiggerFISTs - Windows Public Beta
=================================
Build: beta.4 release candidate (Windows x64)

Run BiggerFISTsSDL.exe. Extract the whole ZIP before launching the game.
Keep SDL3.dll, the configuration files, shaders, and assets beside the EXE.

Requirements
------------
Windows 10/11 x64, a Direct3D 12-capable graphics device, and the Microsoft
Visual C++ Redistributable v14 (x64). The itch app can install the runtime
through the included .itch.toml manifest. If you use the ZIP directly and
Windows reports a missing MSVCP140 or VCRUNTIME140 DLL, install the current
Microsoft Visual C++ Redistributable (x64) from Microsoft.

Keyboard and mouse
------------------
W/A/S/D: move                 Mouse: look
Shift + left/right mouse: charge a normal punch with that arm
Left/right mouse without Shift: charge and launch that arm's Rocket Punch
Space: dodge                  Enter: start or retry
Space/Enter: advance story    K: skip story
V: change view                B: cycle radar display
Tab: cycle aiming guide (crosshair + coverage, trajectory, coverage, classic)
F11: toggle fullscreen        Esc: quit
F10 on Title: turn play-data sharing on or off

Gamepad
-------
Left stick: move              Right stick: look
LT/RT: normal punch           LB/RB: Rocket Punch
A: dodge or confirm           Start: start, retry, or skip
Right stick click: change view
Left stick click: cycle radar display
D-pad up: switch aiming guide
View on Title: turn play-data sharing on or off

Hold both Rocket Punch controls to prepare the combined attack.
The Tutorial explains the controls in play. Japanese tutorial voice has
English subtitles. Story and ending images currently contain Japanese text.

Play data
---------
The Release game can send limited gameplay events to
https://biggerfists-play-data.biggerfists-lab.workers.dev/v1/events
to help improve the beta. The first Title screen explains this and lets you
switch sharing off with F10 or gamepad View. Turning it off removes unsent
local events and the local install ID. The developer retains raw events for
90 days. The itch.io page gives the full list of event categories.

Feedback
--------
Please report bugs and unclear controls on the BiggerFISTs itch.io page.
Include the game version, Windows version, graphics device, and steps to
reproduce when possible. Do not attach personal data or private files.

Asset credits and source links are in CREDITS.txt.
