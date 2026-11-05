# Asset rights review for the public beta

The game can be packaged for testing, but publication requires confirmation
of the rights for every shipped asset. This file records provenance that can
be established from the repository; it is not a license grant.

| Group | Current evidence | Publication status |
| --- | --- | --- |
| Models and textures | The developer previously stated the models and skydome material were self-made. `BaseShield` and the updated background are tracked in this SDL project. | Confirm authorship and any external texture sources. |
| Story and UI images | Copied from the original game into this project. The developer reports the non-BGM/non-beep assets are self-made. | Record author credit and check any embedded font or external image sources. |
| Five BGM WAVs | Browser download history identifies five Pixabay MP3 filenames. All five surviving MP3s decode to exactly the same PCM SHA-256 as the packaged WAVs. | Source pages identified and credited. Preserve source URLs and the Pixabay Content License with the release. |
| Combat WAVs | The developer initially described these as self-made, but exact PCM comparison found Sound Effect Lab, Freesound, and Pixabay source files for seven packaged sounds. Two explosion WAVs exactly match a file downloaded from ChatGPT. | Credit the identified sources and keep their license pages. Check whether any unmatched combat sounds contain third-party samples or edits that an exact comparison would miss. |
| Japanese tutorial voice WAVs | New WAVs supplied from the developer's Audacity workspace. The developer reports the non-system voice assets were self-made. | Record performer/creator credit. |
| System explanation voice WAVs | The developer confirms the shipped system voice was generated with ElevenLabs on the free tier. | **Not cleared for the planned public beta with voluntary donations.** [ElevenLabs docs](https://elevenlabs.io/docs/eleven-creative/quickstart) limit free-tier output to personal, non-commercial use. Replace it, omit it from the release, or obtain express permission. A later upgrade does not establish rights for the earlier free-tier output. |
| `radio_beep.wav` | Converted from the developer-supplied `radioBeep.mp3`. The developer identifies [Radio Beep 2 by backroomsaudiouoloads](https://pixabay.com/sound-effects/technology-radio-beep-2-487087/) as its source; the original MP3 is no longer at the earlier `G:/download/radioBeep.mp3` path. The WAV is 0.549 s and the page rounds its length to 0:01. | The linked page displays the Pixabay Content License. Source is user-attested, not PCM verified. Credit the creator and retain the source link. |
| SDL3 | Vendored SDL 3.4.16. | Include `licenses/SDL3-LICENSE.txt` in the package. |

The BGM and combat effect matches below were established by comparing decoded
PCM, not only filenames. No original MP3 was found for the radio beep, so its
user-provided source cannot be independently matched by PCM. Do not set the
itch.io page to Public while the free-tier ElevenLabs voice remains in the
package. Disclose any AI-generated audio accurately.

These fingerprints can help match a local download to its source page:

| File | Duration | SHA-256 prefix | Source / match status |
| --- | ---: | --- | --- |
| `BGM/boss.wav` | 75.47 s | `986b45693c0b2b3e` | PCM verified: [Video Game Boss Fiight by IHateTuesdays](https://pixabay.com/music/upbeat-video-game-boss-fiight-259885/). |
| `BGM/elevator.wav` | 87.82 s | `ef76a1d0c8637752` | PCM verified: [Hotel Elevator Music by ikoliks_aj](https://pixabay.com/music/elevator-music-hotel-elevator-music-332339/) (source MP3 retained its old `jazz-lounge-elevator-music` filename). |
| `BGM/energetic.wav` | 115.46 s | `6e7a13c5865b3010` | PCM verified: [Energetic Happy & Upbeat Rock Music by RocknStock](https://pixabay.com/music/rock-energetic-happy-amp-upbeat-rock-music-116998/). |
| `BGM/hisAction.wav` | 189.99 s | `147e1835bbdb7b0a` | PCM verified: [Dark Epic by Kulakovka](https://pixabay.com/music/main-title-dark-epic-274990/) (source MP3 retained its old `his-sacrifice` filename). |
| `BGM/win.wav` | 175.99 s | `3673f3549d01e55c` | PCM verified: [Win in the Video Game by CCP-hater](https://pixabay.com/music/video-games-win-in-the-video-game-191820/). |
| `Tutorial/radio_beep.wav` | 0.55 s | `ba11869fa35ac952` | User-identified source: [Radio Beep 2 by backroomsaudiouoloads](https://pixabay.com/sound-effects/technology-radio-beep-2-487087/); PCM match unavailable. |

The identified music pages display the Pixabay Content License. Its summary
allows using and adapting content in a larger creative work, but prohibits
standalone distribution. The game integrates these tracks as background music;
do not offer the audio files separately. Record the relevant source page and
license with the release. Some pages are Content ID registered, which may
affect promotional videos even when game use is permitted.

Seven packaged combat effects were also exact PCM matches:

| Game WAV | Original source | Terms shown at source |
| --- | --- | --- |
| `Sp3.wav` | [Sound Effect Lab: 超必殺技発動](https://soundeffect-lab.info/sound/battle/) | Game use permitted, including an exposed sound file; credit optional. |
| `enemy_is_hit.wav` | [Sound Effect Lab: ロボットを強く殴る3](https://soundeffect-lab.info/sound/machine/) | Same Sound Effect Lab terms. A second local copy downloaded from ChatGPT has identical PCM. |
| `boss_change_mode.wav` | [Sound Effect Lab: 巨大ロボットが腕を動かす1](https://soundeffect-lab.info/sound/machine/) | Same Sound Effect Lab terms. |
| `direction_set.wav` | [Sound Effect Lab: 決定ボタンを押す13](https://soundeffect-lab.info/sound/button/) | Same Sound Effect Lab terms. |
| `object-falling.wav` | [Pixabay: Object Falling by Universfield](https://pixabay.com/sound-effects/film-special-effects-object-falling-143024/) | Pixabay Content License. |
| `sharp_whoosh.wav` | [Freesound: Whoosh #1 by Kinoton](https://freesound.org/people/Kinoton/sounds/427823/) | CC0. |
| `boss_riser.wav` | [Freesound: Sci-fi riser synth whoosh by feastingfrog](https://freesound.org/people/feastingfrog/sounds/760190/) | CC0. |

`battle_explosion.wav` and `explosion.wav` match a file downloaded from a
ChatGPT page. The original creation method is not established from that
download record. `OLD/whoosh.wav` matches a Freesound CC0 file but is **not**
included in the package. See [Sound Effect Lab's game distribution FAQ](https://soundeffect-lab.info/faq/)
and each Freesound page for the current terms.
