# Asset rights review for the public beta

The game can be packaged for testing, but publication requires confirmation
of the rights for every shipped asset. This file records provenance that can
be established from the repository; it is not a license grant.

| Group | Current evidence | Publication status |
| --- | --- | --- |
| Models and textures | The developer previously stated the models and skydome material were self-made. `BaseShield` and the updated background are tracked in this SDL project. | Confirm authorship and any external texture sources. |
| Story and UI images | Copied from the original game into this project. The developer reports the non-BGM/non-beep assets are self-made. | Record author credit and check any embedded font or external image sources. |
| Five BGM WAVs | The developer reports these came from free online assets. File metadata contains only an FFmpeg encoder tag; the repository has no source URLs or license texts. | **Unverified:** find each download page and confirm redistribution, modification, and attribution terms. |
| Combat WAVs | The developer reports these were self-made. | Record author credit. |
| Japanese tutorial voice WAVs | New WAVs supplied from the developer's Audacity workspace. The developer reports the non-system voice assets were self-made. | Record performer/creator credit. |
| System explanation voice WAVs | The developer reports AI was used. | Disclose generative AI on the itch.io page; confirm the voice tool's commercial/public-use terms. |
| `radio_beep.wav` | Converted from the developer-supplied `radioBeep.mp3`, reported as a free online asset. The original MP3 is no longer at the earlier `G:/download/radioBeep.mp3` path; the WAV has only an FFmpeg encoder tag. | **Unverified:** find its download page and confirm redistribution and attribution terms. |
| SDL3 | Vendored SDL 3.4.16. | Include `licenses/SDL3-LICENSE.txt` in the package. |

Filename-only internet searches did not establish an original source for the
BGM or radio beep. A similarly named file is not evidence that the audio is
the same recording or carries the same license. Do not set the itch.io page
to Public until the unresolved rights are confirmed or the relevant assets
are replaced. Disclose the AI system voice accurately.

These fingerprints can help match a local download to its source page:

| File | Duration | SHA-256 prefix | Source / license |
| --- | ---: | --- | --- |
| `BGM/boss.wav` | 75.47 s | `986b45693c0b2b3e` | Unknown |
| `BGM/elevator.wav` | 87.82 s | `ef76a1d0c8637752` | Unknown |
| `BGM/energetic.wav` | 115.46 s | `6e7a13c5865b3010` | Unknown |
| `BGM/hisAction.wav` | 189.99 s | `147e1835bbdb7b0a` | Unknown |
| `BGM/win.wav` | 175.99 s | `3673f3549d01e55c` | Unknown |
| `Tutorial/radio_beep.wav` | 0.55 s | `ba11869fa35ac952` | Unknown |
