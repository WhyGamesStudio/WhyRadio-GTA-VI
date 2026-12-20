# WhyRadio for PortWatch VI

[Project](https://github.com/WhyGamesStudio/WhyRadio-GTA-VI) · [Download and release notes](https://github.com/WhyGamesStudio/WhyRadio-GTA-VI/releases/tag/v0.4.0) · [PortWatch VI mods](https://portwatchvi.com/mods)

## Listing

**WhyRadio 0.4.0 — Custom radio stations for VODKA**

Turn local music folders into GTA VI radio stations with their own artwork and live schedules. Shuffle the entire station, number artists and albums for a planned set, or add an occasional station ID. Each file plays once per cycle.

| Field | Details |
| --- | --- |
| Maintainer | [Why Games Studio](https://github.com/WhyGamesStudio) |
| License | [MIT](../LICENSE) with [third-party notices](../THIRD_PARTY_NOTICES.txt) |
| Platform | Windows x64, GTA VI build 1.0.2.1 |
| Requirements | VODKA, VISE Game UI, matching build profiles. Built with VISE SDK 0.6.2. ViceHook is optional for the bridge. |
| Conflicts | Other station list replacements, including GTA6 Custom Radio |
| Status | Experimental. Live gameplay verification pending. |

## Reproduction

Follow the [installation guide](../README.md#start-with-one-song). Add an MP3 longer than a minute to `Documents\Radios-GTA-VI\My FM`. Restart, select My FM on the wheel, switch away for 30 seconds of gameplay and return.

**Expected behavior** — Playback joins the current broadcast position, including the time spent tuned away.

**Offline results** — Both automated suites passed, including simulated wheel registration, headphone selection, scheduling and host startup. Audio was detected at the midpoint of 65 local tracks. These checks did not exercise rendering or GPU settings. See the [test procedure](BUILD.md).

[New mod submission](https://github.com/ZifanWang1996/portwatchvi-labs/issues/new?template=mod.yml) · [Creator Desk](https://portwatchvi.com/creators)
