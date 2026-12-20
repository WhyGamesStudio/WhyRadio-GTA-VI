<img src="docs/banner.svg" width="100%" alt="WhyRadio — Your music on the GTA VI radio wheel">

# WhyRadio

Turn a folder of music into a station on the GTA VI radio wheel. Give each station its own artwork, shuffle the whole library, or plan a show down to the ad break.

**[Download WhyRadio for Windows x64](https://github.com/WhyGamesStudio/WhyRadio-GTA-VI/releases/download/v0.4.0/WhyRadio-0.4.0-win64.zip)** · [Release notes](https://github.com/WhyGamesStudio/WhyRadio-GTA-VI/releases/tag/v0.4.0) · [Build and test](docs/BUILD.md) · [MIT license](LICENSE)

> **Experimental · v0.4.0** targets GTA VI build **1.0.2.1** on Windows x64 with VODKA and [VISE](https://github.com/letilav0/VISE). Automated tests pass. In-game validation of this release is still pending.

## Start with one song

1. Close the game. Check that `vise_core.dll` sits next to `vodka.exe` and that `profiles` contains `1.0.2.1.json` and `natives.1.0.2.1.json`. WhyRadio needs the VISE Game UI API and was built with SDK 0.6.2.
2. Extract the **win64** ZIP. If VISE loads your plugins directly, copy **plugins** next to `vodka.exe`. If you use the ViceHook bridge, copy **plugins**, **mods** and **WhyRadioHost** there. Merge with existing folders.
3. In Windows **Documents**, create `Radios-GTA-VI`. Make a folder inside it called `My FM` and drop in an MP3. Add a square `cover.png` if you want an icon.
4. Launch the game, enter a car and select **My FM** on the radio wheel. On foot, equip the character's headphones and turn on the radio.

~~~text
Documents/
└── Radios-GTA-VI/
    ├── My FM/
    │   ├── Midnight Drive.mp3
    │   └── cover.png
    └── Sunday FM/
        └── Slow Morning.mp3
~~~

Each station gets its own `FM.ini` on startup. You can leave it alone. **Restart the game after adding files or editing settings.** No setup scripts are required.

## Tune in live

Switch away for 40 seconds of gameplay and the station will be 40 seconds further along when you return. WhyRadio uses the active game timer, so the schedule keeps moving when the radio is off or you leave a car. When that timer stops, the schedule pauses. Relaunching the game starts a new session.

Each playable file gets one turn per cycle. When the last file ends, the station starts another cycle and reshuffles the parts you left random.

## Choose what appears on the wheel

Paths below start inside a station folder. Mix these layouts freely. The filename supplies the title, and the folders supply the artist and album.

| File | Title | Second line |
| --- | --- | --- |
| `Orbit.mp3` | Orbit | |
| `Nova/Orbit.mp3` | Orbit | Nova |
| `Nova/Nightfall/Orbit.mp3` | Orbit | Nova - Nightfall |
| `1-Nova/2-Nightfall/3-Orbit.mp3` | Orbit | Nova - Nightfall |
| `Nova/Nightfall/A6-Station ID.mp3` | Station ID | Advertisement |

- **Music** · MP3, WAV, FLAC and unprotected AAC in M4A. M4A playback uses Windows Media Foundation.
- **Artwork** · Place `cover.png`, `cover.jpg` or `cover.jpeg` in the station folder. 512 × 512 pixels is a good size.
- **Stations** · Up to 16 custom stations, sorted by name. Empty folders stay off the wheel.

## Choose the play order

Open the station's `FM.ini` and find `[Radio]`.

| Setting | What plays next |
| --- | --- |
| `Mode=Auto` (default) | Play numbered items first, lowest to highest. Shuffle ties and any remaining items. Apply this rule separately to artists, albums and tracks. |
| `Mode=Random` | Shuffle songs across all artists and albums every cycle. Numbered ads keep their local slots. |

In **Auto**, WhyRadio finishes a folder before moving to the next. Leave artists unnumbered to shuffle the artists while keeping the songs inside each album in order.

~~~text
My FM/
├── 1-Nova/
│   ├── 1-Nightfall/
│   │   ├── 1-Orbit.mp3
│   │   ├── A2-Station ID.mp3
│   │   ├── 3-Eclipse.mp3
│   │   ├── Afterglow.mp3
│   │   └── Horizon.mp3
│   └── 2-Dawn/
│       └── First Light.mp3
└── 2-Coastline/
    └── Waves.mp3
~~~

Here, **Orbit → Station ID → Eclipse** plays first. Afterglow and Horizon follow in either order, then First Light and Waves.

### Add a station ID or ad

- `A-Spot.mp3` plays once at a random point in the cycle. Lowercase `a-` works too.
- `A6-Spot.mp3` and `6A-Spot.mp3` both use local order 6. In Auto, number the sequence without gaps for an exact slot.
- In Random, a root ad counts the whole station. An album ad counts only tracks from that album, even when songs from other albums play between them. If the group is too short, the ad goes last.
- If a song title starts with a literal `A-`, give the file another name and set `Title` below.

## Optional settings

<details>
<summary><strong>Edit names and track order in FM.ini</strong></summary>

~~~ini
[Radio]
Mode=Auto

[Track 1]
File=1-Nova\1-Nightfall\1-Orbit.mp3
Order=auto
Title=Orbit
Artist=Nova
Album=Nightfall
~~~

`[Track 1]` identifies the entry. Use `Order=auto` to follow the filename or enter a number to override it in Auto mode. Edit `Title`, `Artist` and `Album` to change the display text. Save as UTF-8.

WhyRadio appends new tracks and skips missing files. To keep your edits when moving a song, update `File` to match its path relative to the station. To regenerate everything, move `FM.ini` outside the station and restart. Older Portuguese settings still work.

</details>

<details>
<summary><strong>Adjust volume or use local playlists</strong></summary>

Create `Documents\Radios-GTA-VI\WhyRadio.ini` with the sections you need.

~~~ini
[WhyRadio]
Volume=38

[Playlists]
Favorites=D:\Music\Favorites.m3u8
~~~

Volume ranges from 0 to 100. WhyRadio plays through the default Windows audio output with its own volume control. Local UTF-8 M3U and M3U8 playlists loop in the listed order. A station folder with audio takes priority over a playlist of the same name. Streaming links are unsupported.

</details>

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Station missing | Disable GTA6 Custom Radio and other station list replacements. Check the profiles, then fully restart the game. |
| Station is silent | Try a known working MP3. Check the Windows output device and WhyRadio volume. Files with unreadable durations are skipped. |
| Numbers seem to be ignored | Check for `Mode=Random` or an existing `Order` override. Switch to `Mode=Auto` for folder order. |
| Need more detail | Open `Documents\Radios-GTA-VI\WhyRadio.log` and look for `Wheel registered`, `Schedule` and `Tuned to`. With the bridge, also check `WhyRadioHost/host.log`. Remove personal paths before sharing logs. |

To uninstall, close the game and remove `plugins/WhyRadio.asi`, `mods/WhyRadioHost.asi` and the mod's `WhyRadioHost` folder. Your music stays in Documents.

## Credits

WhyRadio is an independent project by [Why Games Studio](https://github.com/WhyGamesStudio), licensed under [MIT](LICENSE). See [third-party licenses and credits](THIRD_PARTY_NOTICES.txt). The download contains no music, game files or VISE profiles. Use audio you have permission to play.

This project is unaffiliated with Rockstar Games or Take-Two Interactive.

---

portwatch-verify-gqucv2v4cfw5
