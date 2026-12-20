# WhyRadio 0.4.0

**[Download the Windows x64 ZIP](https://github.com/WhyGamesStudio/WhyRadio-GTA-VI/releases/download/v0.4.0/WhyRadio-0.4.0-win64.zip)** · [Installation and setup](https://github.com/WhyGamesStudio/WhyRadio-GTA-VI/blob/v0.4.0/README.md) · [SHA-256 checksum](https://github.com/WhyGamesStudio/WhyRadio-GTA-VI/releases/download/v0.4.0/WhyRadio-0.4.0-SHA256.txt)

Create a station by putting an MP3 in `Documents\Radios-GTA-VI\My FM`. Add a square `cover.png` for artwork and restart the game.

## What's included

- Tune back into a station where its broadcast has reached during gameplay.
- Use `Mode=Auto` to order artists, albums and tracks by number, or `Mode=Random` to shuffle the whole station once per cycle.
- Drop in `A-Spot.mp3` for a random break or `A6-Spot.mp3` for local order 6.
- Customize track labels in the automatically generated English `FM.ini`. Existing Portuguese settings still work.

## Compatibility

Experimental release for GTA VI build **1.0.2.1** on Windows x64 with VODKA, VISE Game UI and the matching profiles. Direct VISE users only need the **plugins** folder. ViceHook bridge users should copy **plugins**, **mods** and **WhyRadioHost** beside `vodka.exe`. Disable other station list replacements.

The schedule restarts with each game session. Playback uses the Windows default audio output.

## Verification

Both automated suites passed, covering scheduling, simulated wheel and headphone selection, and bridge startup. A separate decoder check found audio at the midpoint of all 65 test tracks. **In-game testing of this release is pending.**
