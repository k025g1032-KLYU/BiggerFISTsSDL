# BiggerFISTs - Public Beta

## Short description

Pilot a giant robot in first person, defend the Base, and fight through two
days of attacks before facing a multi-form Boss.

## Description

**BiggerFISTs** is a Windows PC action game about defending a Base from incoming
machines and projectiles. Move inside the arena, operate the two arms
independently, charge ordinary punches, and launch Rocket Punches that fly
through multiple targets and return. Dodge incoming attacks and discover the
combined attack during the Boss fight.

This is **public beta.4**. It includes a voiced Tutorial with English
subtitles, a practice area, Day1, Day2, a Boss battle, and an ending. Feedback
on difficulty, clarity, performance, and bugs is welcome in the page comments.
The story and ending images currently contain Japanese text; gameplay UI and
Tutorial instructions are in English.

### Controls

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Move / look | WASD / mouse | Left / right stick |
| Normal Punch | Hold Shift + left or right mouse button | LT / RT |
| Rocket Punch | Hold left or right mouse button | LB / RB |
| Dodge / confirm | Space | A |
| Start / retry | Enter | Start |
| Change view | V | Right stick click |
| Cycle radar | B | Left stick click |
| Switch aiming guide | Tab | D-pad up |
| Fullscreen | F11 | - |

Hold both Rocket Punch controls to prepare the combined attack. The two arms
can be used independently. Japanese tutorial voice has English subtitles.

### Download and requirements

- Windows 10/11 x64; Direct3D 12-capable graphics device.
- Download the Windows ZIP, extract the whole folder, then run
  `BiggerFISTsSDL.exe`. The itch app can launch the game directly.
- The game requires Microsoft Visual C++ Redistributable v14 (x64). The itch
  app can install it through the included manifest. For direct ZIP use, install
  it from Microsoft if Windows reports a missing `MSVCP140` or `VCRUNTIME140` DLL.
- Keyboard and mouse are supported. Gamepad support is available; feedback
  on controller compatibility is especially welcome.

### Play data and privacy

The Windows Release build can send limited play events to
`https://biggerfists-play-data.biggerfists-lab.workers.dev/v1/events`.
The data includes a random installation ID and session ID, game build and
encounter configuration identifiers, phase and Tutorial progress, battle and
wave results, aggregate combat actions, Boss attack events, and whether a
gamepad was used during play. It does not include names, accounts, screenshots,
recordings, or a frame-by-frame input history.

The first Title screen explains sharing. Press **F10** or gamepad **View** on
Title to switch it off. When off, the game stops generating and uploading
events and clears its unsent local queue and install ID. A request already in
flight may finish. Raw events are retained for 90 days. Network failure does
not prevent play.

### Known beta limitations

- Some visual effects and model animations are still being refined.
- Story and ending text in the image panels has no English translation yet.
- Physical gamepad compatibility and rumble need broader device testing.

### What's new in beta.4

- In the Defense tutorial, training missiles arrive from an open side of the
  arena when you stand too close to a wall.
- Bombus can turn toward you while charging ShatterSting and while firing
  Swarmfall. Watch for the needles, the expanding ring, and the radio messages.

### Credits and disclosure

Models, UI, story art, and Japanese personnel voice: created by the developer.
Some combat sounds use licensed third-party samples; see the credits below.
System explanation voice: generated with [Kokoro-82M by hexgrad](https://huggingface.co/hexgrad/Kokoro-82M) (Apache-2.0). Music from
Pixabay: [Hotel Elevator Music by ikoliks_aj](https://pixabay.com/music/elevator-music-hotel-elevator-music-332339/),
[Energetic Happy & Upbeat Rock Music by RocknStock](https://pixabay.com/music/rock-energetic-happy-amp-upbeat-rock-music-116998/),
[Dark Epic by Kulakovka](https://pixabay.com/music/main-title-dark-epic-274990/),
and [Win in the Video Game by CCP-hater](https://pixabay.com/music/video-games-win-in-the-video-game-191820/).
The Boss track is [Video Game Boss Fiight by IHateTuesdays](https://pixabay.com/music/upbeat-video-game-boss-fiight-259885/).
Combat effects include [Sound Effect Lab](https://soundeffect-lab.info/),
[Object Falling by Universfield on Pixabay](https://pixabay.com/sound-effects/film-special-effects-object-falling-143024/),
[Whoosh #1 by Kinoton on Freesound](https://freesound.org/people/Kinoton/sounds/427823/),
and [Sci-fi riser synth whoosh by feastingfrog on Freesound](https://freesound.org/people/feastingfrog/sounds/760190/).
The normal-punch whoosh is an edited cut of [Whoosh - 70cm metal pipe - OS ST 1 by Sadiquecat](https://freesound.org/people/Sadiquecat/sounds/855833/).
The radio beep is credited as [Radio Beep 2 by backroomsaudiouoloads](https://pixabay.com/sound-effects/technology-radio-beep-2-487087/)
according to the developer's source record. Select the appropriate
generative-AI disclosure in itch.io's project settings. See `ASSET_RIGHTS.md`
before making this draft public.
