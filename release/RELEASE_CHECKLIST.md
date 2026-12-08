# BiggerFISTs public beta release candidate

## Current candidate — beta.4

**Status: local release candidate for Draft review.** The default-settings
keyboard/mouse clear and a launch on Windows without Visual Studio are still
pending. See the beta.4 playtest report in `dist/beta.4-review/`.

- Upload artifact: `dist/BiggerFISTs-beta.4-windows-x64.zip` (135.46 MiB),
  with the adjacent `.sha256` file. Verified all 202 payload hashes after a
  fresh extraction. The archive has 203 files including the manifest of hashes.
- Built under `build/beta4` from the current worktree at
  `3108d8dbc75de35b5b8039b535019298da26946c`. The binary's build ID is
  `3108d8dbc75d-beta.4`. The review directory records the worktree changes
  and their hashes. The beta.3 archive still matches its original SHA-256.
- Debug and Release builds succeeded. Both configurations passed all 31
  CTests. The extracted beta.4 executable was also used for Windows UI
  checks and GPU replay captures.
- The manifest specifies `BiggerFISTsSDL.exe` and `vcredist-v14-x64`.
  Bundle checks verified the eight Kokoro WAVs, both Boss warning WAVs,
  the ring model and texture, shaders, credits, and SDL license.
- Use the beta.4 cover and five gameplay captures in `dist/beta.4-review/`.
  Use `ITCH_PAGE.md` and `UPLOAD_GUIDE.md` for the page. Confirm the remaining
  asset evidence in `ASSET_RIGHTS.md` before changing visibility to Public.

## Historical candidate — beta.3

- The normal Punch swing uses the current edited `whoosh.wav` at gain `1.0`. The edited `sharp_whoosh.wav` and `boss_riser.wav` are also included. The developer confirms all three are cuts of earlier clips; `ASSET_RIGHTS.md` records their sources and the verification limits.
- CMake now copies all 25 runtime configuration and replay files on every game build. Debug and Release builds succeeded; each configuration passed all 30 CTests. The Release executable reports build ID `0c5ca02096c8-beta.3` to play-data telemetry, separating it from beta.2.
- The beta.3 ZIP contains the Kokoro system voices, the current combat audio, the current config, the player README, credits, `.itch.toml`, and SDL license. ZIP payload hashes matched the staged files; no archived ElevenLabs/Kokoro/OLD source folders are packaged.
- A clean extraction of beta.3 rendered 30 GPU frames in both Title and Boss preview. This is a smoke test, not a full playthrough or an audio listening check.
- Before packaging a future release label, configure CMake with `-DBIGGERFISTS_BUILD_LABEL:STRING=<version>`. `PackageRelease.ps1` rejects a ZIP whose version does not match that configured label.

## Kokoro system voice update (beta.2)

- The eight active English system-check WAVs were replaced with the developer's Kokoro-82M recordings. Seven use the supplied `Kokoro/tuned` versions; `system_check_start.wav` uses the supplied `Kokoro` version. Each active file matches its source by SHA-256.
- All eight are mono 24 kHz, 16-bit PCM WAVs, with durations from 3.99 to 4.76 seconds. Audio gain and tutorial timing code were not changed.
- Debug and Release game builds succeeded. `CombatFeedbackTests` and `TutorialSessionTests` passed in both configurations. The packaged beta.2 game passed a 30-frame GPU smoke test.
- `dist/BiggerFISTs-beta.2-windows-x64.zip` contains exactly eight active system-check WAVs. Their SHA-256 hashes match the new source files; neither archived ElevenLabs recordings nor Kokoro working copies are included. The packaged credits identify Kokoro-82M.
- An uninterrupted human playthrough and real-device listening of beta.2 remain to be done before publication. The earlier beta.1 ZIP remains a historical review package and must not be uploaded.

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

## Historical beta.3 publication checks

1. The five BGM and five unchanged third-party combat effects have exact decoded-audio source matches. The developer confirms three edited Freesound effects. The normal Punch whoosh's archived clip identifies [Sadiquecat's CC0 source](https://freesound.org/people/Sadiquecat/sounds/855833/) by embedded metadata, duration, size, and format, without remote PCM comparison. The developer identified a [Pixabay source for the radio beep](https://pixabay.com/sound-effects/technology-radio-beep-2-487087/), but the original MP3 is unavailable for direct comparison. Keep source pages and license records, and check other unmatched effects for third-party samples.
2. The beta.1 system voices were made with ElevenLabs on its free tier and must not be published. Beta.3 packages eight Kokoro-82M replacements. Confirm the ZIP being uploaded is beta.3, retain the [model](https://huggingface.co/hexgrad/Kokoro-82M) and [official demo](https://huggingface.co/spaces/hexgrad/Kokoro-TTS) source links, and disclose AI audio on itch.io.
3. Have a person play the exact extracted ZIP from Title to Ending without development skips, listening to BGM, voices, and effects. Record any blocking issue before upload.
4. Test the ZIP on a Windows PC without Visual Studio. Verify the Visual C++ Runtime path, keyboard/mouse, gamepad connection and rumble if a gamepad is available.
5. Publish only after the page, screenshots, privacy text, credits, and downloadable build all match the same candidate.

The beta.3 ZIP is still a **release candidate for review** until the remaining
asset and human playthrough checks are complete. The developer handles itch.io
upload and visibility.
