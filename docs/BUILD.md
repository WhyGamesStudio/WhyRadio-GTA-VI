# Building WhyRadio

Use Windows x64, Visual Studio 2022 with Desktop development with C++, a Windows SDK and CMake 3.22 or newer. The repository includes the build dependencies. Building and running the automated tests requires no game installation.

~~~powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix dist
~~~

Package the contents of `dist` at the root of the ZIP. The Windows workflow publishes the same folder as its build artifact. Keep `build/sim` out of game installations. It contains simulated host modules for testing.

## Automated tests

- **radio** generates temporary WAV files to test seeking, schedule progression, folder grouping, ad placement, tuning and cycle boundaries. It simulates the wheel, vehicle and headphone states.
- **host** loads the bridge with isolated test modules to check profile setup and duplicate instance prevention.

For an optional decoder check, make a disposable copy of your library and run the following command. It can write `FM.ini` and `WhyRadio.log` in the copy. It samples each track at its midpoint, so intentional silence may require a manual check.

~~~powershell
.\build\Release\whytests.exe --check-copy "D:\Test\Radios-GTA-VI"
~~~

## How tuning works

The VISE tick reads the game timer and selected station. A worker measures track durations and builds a schedule per station. Cumulative track times let the player find the current track and seek directly to its elapsed position. Only the station being heard needs an active playback decoder.

`src/schedule.hpp` treats each folder as a unit in Auto mode. In Random mode, a numbered ad keeps its position among the tracks that belong to its folder. Local M3U and M3U8 lists retain their declared order.

`src/wheel.hpp` targets build 1.0.2.1. Recheck the executable identity, wheel layout and interface before supporting a different game build.

## In-game verification checklist

1. Start a session with two test stations and one stock station. Check artwork and labels.
2. Tune away for 30 seconds, return and check the elapsed position. Repeat with the radio off, then with the game paused.
3. On foot, equip the character's headphones. Test a custom station, a stock station and radio off. Repeat while entering and leaving a vehicle.
4. Play a short set with `A2-Break.mp3`. Check the next cycle in both modes.
5. Record the runner version, game build, observed behavior and any conflicting mods. Redact personal paths and filenames from shared logs.
