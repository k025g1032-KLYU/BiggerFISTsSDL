# BiggerFISTs public beta release candidate

## Build and package

- Source gameplay commit at preparation start: `473b5df0fcb54017506a47abe5f8dd4eda1c0fec` on branch `v0.7`.
- Release and Debug game targets built on Windows x64 with the pinned SDL 3.4.16 submodule.
- `BattleReplayTests` was missing `TutorialSession.cpp` in its CMake source list; the release preparation fixes that link error.
- Release CTest: **30/30 passed**. Debug CTest: **30/30 passed**.
- Telemetry Worker unit tests: **4/4 passed**. No new Worker deployment was made.
- ZIP contains one game EXE, `SDL3.dll`, four DXIL shaders, runtime configuration, referenced OBJ/MTL/textures, UI/story PNGs, 44 WAV files, the itch app manifest, player README, asset credits, and SDL license. It contains no test EXEs, editor, replay scripts, `.blend`, `.aseprite`, `.mdp`, or `.pdb` files.
- The clean extracted ZIP launched and rendered the Title screen at 1280x720. A separate extracted copy with `display.cfg` set to 1600x900 also rendered the Title screen.
- SHA-256 verification of the packaged payload files found no missing or modified files; the ZIP itself must be rehashed after the final packaging run.

## Game checks

- Six packaged battle previews passed 30-frame GPU smoke tests: MissileUnit, Bomber, ChargeUnit, Day1, Day2, and Boss.
- Longer input-replay GPU captures passed for Day1, Day2, and Boss. The screenshots in `screenshots/` come from the current Release game and show the updated mountain background.
- The full-game GPU replay reached Ending and returned to Title, but used development skip commands. `FullGameIntegrationTests` drives Day1, Day2, and Boss with gameplay input; its Boss test adjusts generator HP for that automated controller. These checks do **not** replace an uninterrupted human playthrough of the shipped ZIP at default settings.
- `PlayTelemetryTests` covers the Title notice state, opt-out persistence, offline queue, retry, and session IDs. An actual network-disconnected human session and controller rumble were not tested in this preparation pass.

## Before making the itch.io page Public

1. All five BGM sources and seven packaged third-party combat effects have been identified by exact decoded-audio comparison and credited in `ITCH_PAGE.md`. The developer identified a [Pixabay source for the radio beep](https://pixabay.com/sound-effects/technology-radio-beep-2-487087/), but the original MP3 is unavailable for direct comparison. Check whether unmatched combat sounds contain edited third-party samples; exact matching cannot find edits. Keep source pages and license records.
2. The developer confirms the shipped system voices were made with ElevenLabs on its free tier. Its terms limit free-tier output to personal, non-commercial use. Do **not** publish this ZIP with those WAVs for the planned beta with voluntary donations. Prepare a version without them, replace them with freshly licensed audio, or obtain express permission; a later paid subscription does not establish rights for the old files. Disclose any AI audio on itch.io.
3. Have a person play the exact extracted ZIP from Title to Ending without development skips, listening to BGM, voices, and effects. Record any blocking issue before upload.
4. Test the ZIP on a Windows PC without Visual Studio. Verify the Visual C++ Runtime path, keyboard/mouse, gamepad connection and rumble if a gamepad is available.
5. Publish only after the page, screenshots, privacy text, credits, and downloadable build all match the same candidate.

The current ZIP is a **release candidate for review**, not yet a rights-cleared
public build. The developer handles itch.io upload and visibility.
