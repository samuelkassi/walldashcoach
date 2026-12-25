# Wall Dash Coach

A BakkesMod plugin for Rocket League that measures your wall dash attempts in freeplay and tells you why each one worked or failed.

It trains the controlled two-press method: a short first jump off the wall, a flick of the stick, then a second jump that dodges the car back onto the wall. It works in freeplay only and does nothing in online matches. It is built for controllers.

![The overlay after a make, with timing bars at the top and the stick display and speed gain at the bottom](https://raw.githubusercontent.com/samuelkassi/walldashcoach/main/docs/images/overlay-make.jpg)

## Getting started

1. Install it from bakkesplugins.com, or build it from source as described below.
2. Go into freeplay, drive up a wall and try a wall dash.
3. Read the overlay. Press F2 and find Wall Dash Coach under Plugins to move panels or change settings.

## Reading the overlay

The default view shows the timing bars, the verdict, the stick display and speed gain. Session stats, distance from the wall and surface notes are off until you turn them on under Overlay panels in the settings window.

**At the top:**

- **Press to press:** time from the first jump press to the second. Red on the left means too early, because the second press does nothing until the wheels leave the wall, about 58 ms after the first jump on a flat wall. Green and yellow follow, then red for too late. The limits move with your speed at the first press, because going faster is more forgiving.
- **Hold:** how long you held the first jump.
- **Release to press:** time from letting go of the first jump to the second press. This one is for information, and has no target.
- **Verdict:** MAKE or MISS, with the reason for a miss.

If you touched the wall but didn't stick, the verdict shows up to two things to try next. It compares press timing at your speed, first jump hold, flip angle, approach speed and upward travel. The further a value is past green, the higher it ranks. If everything was in range, you'll see "no single cause". These hints never change whether the dash counts as a make.

![The overlay after a miss, reporting a flip angle of 44 degrees as too forward](https://raw.githubusercontent.com/samuelkassi/walldashcoach/main/docs/images/overlay-miss.jpg)

**At the bottom:**

- **Stick display:** your stick's path from the first press to the flip, one dot per tick, so widely spaced dots mean a fast flick. The coloured rim marks good flip angles for the wall you are on. The line shows the direction you actually flipped, and the yellow diamond is your dodge deadzone. The game adds up pitch, yaw and roll to compare against the deadzone, which is why it is a diamond rather than a circle.
- **Speed gain:** what the dash gained or lost, with your speed before and after.
- **Max distance from the wall** (optional).
- **Session stats** (optional): makes and attempts with the success rate, average press to press and average speed gain of makes, split by wall. Flat walls, curves and corners, and slowed-down play are counted separately. The speed gain can be turned off.
- **Surface note** (optional, at the top): shows when an attempt on a curve or corner is logged separately.

Three greens almost always means a make. If you are missing, start with press to press and flip angle, as those matter most. Going faster helps too.

Times are in game time, so at 50% speed the overlay also shows the real time your hands took.

## Options

**Upgrading from 1.2** keeps your saved bands. Use **Apply updated 1.3 bands** once to update only settings that still match the previous defaults. This includes any values you set back to those defaults yourself. The update skips changes that would put green above yellow and reports them in the console. The button disappears after use. All bands are tunable.

| Setting | New default | Where to adjust it |
|---|---|---|
| Press below 1300 uu/s | Green through 100 ms, yellow through 108 ms | Press to press bands |
| First jump hold | Green through 50 ms, yellow through 67 ms | Advanced, Hold bands |
| Flip angle | Green from 50 to 80 degrees, yellow out to 45 and 90 | Flip angle bands |
| Slow approach (`walldash_slow_speed`) | Below 1450 uu/s | Didn't stick |
| Upward travel (`walldash_upward_angle`) | Above 15 degrees | Didn't stick |

Everything can be changed in the settings window, including every band and each panel's position and size. Make and miss rules, hold bands, surface detection and logging are under Advanced.

**Chain dashes** (off by default): shows your current and best chain and the speed lost between dashes. A chain continues while each dash is a make and the next jump comes within 1 second of landing. An optional counter under Advanced tracks how many chain dashes you have recorded per wall.

**Fast dashes:** dashes faster than a speed you choose (2100 uu/s along the wall at the first press by default) can be shown separately in the session stats or left out of them, and can also be left out of the attempt CSV.

**Hiding the overlay:** hiding the overlay only stops it being drawn. Attempts are still added to the session stats and saved to the CSV, so the numbers are up to date when you show it again.

**Pause logging:** a tickbox at the top of the settings window stops attempts being saved, without turning the plugin off. A yellow note on the overlay shows while it is on, even when the rest of the overlay is hidden, and it is always off when the game starts.

**Buttons:** to show or hide the overlay, or pause and resume logging, from a button, bind `walldash_toggle_overlay` or `walldash_toggle_logging` in BakkesMod's Bindings tab. Each prints what it changed to the console.

![The overlay with the chain counter and speed lost between dashes showing](https://raw.githubusercontent.com/samuelkassi/walldashcoach/main/docs/images/overlay-chain.jpg)

![The settings window with its sections collapsed](https://raw.githubusercontent.com/samuelkassi/walldashcoach/main/docs/images/settings.jpg)

**Console commands** (F6):

| Command | What it does |
|---|---|
| `walldash_reset_stats` | Clears the session stats, best chain and last result. |
| `walldash_console_log 1` | Also prints each attempt to the console. |
| `walldash_attempt_log 0` | Stops saving attempts to a file. On by default. |
| `walldash_logging_paused 1` | Pauses saving attempts until set back to `0` or the game restarts. |
| `walldash_toggle_overlay` | Shows or hides the overlay. Attempts are still tracked and saved while it is hidden. |
| `walldash_toggle_logging` | Pauses or resumes saving attempts. |
| `walldash_debug_log 1` | Starts a detailed per-tick log. Set to `0` to stop. |
| `walldash_debug_status` | Prints session stats, log paths and how many times each game event fired. |

## Your data

Each attempt is saved as one row in `<BakkesMod data folder>/walldashcoach/attempts_YYYY-MM-DD.csv`, which is easy to open in a spreadsheet or pandas. If the previous file has different columns or ends with an interrupted row, logging continues in a numbered file such as `attempts_YYYY-MM-DD_2.csv`. These files stay on your PC. **The plugin sends nothing anywhere.**

### Sharing your data

This is optional and not in the settings window. If you would like to share your attempts or suggest tighter bands, run this in the console:

```
walldash_export_share_data
```

Each export writes copies to a new numbered folder under `<BakkesMod data folder>/walldashcoach/share/`, with timestamps removed and session ids replaced by plain numbers. Check the console for the new folder and any skipped files. Share only CSVs from that folder. They still contain your inputs, car movement and controller deadzones. Sending them is entirely up to you. To share them or suggest tighter bands, message `samuelkassi` on Discord.

**What happens to shared data:** please send the exported copies, not your original files. The only way they are used is to inform the plugin's default values for a successful wall dash, such as timing, speed and flip angle. They will not be published. I keep them until I have adjusted the defaults or for one month after you send them, whichever comes first, and then delete my copies.

## Where the numbers come from

The updated bands draw on 9,797 normal-speed flat-wall dashes by one controller player without air roll. Tune them to your own inputs and approach speed.

- [What drives a make](https://github.com/samuelkassi/walldashcoach/blob/main/docs/CALIBRATION.md): flip angle, timing and speed.
- [Chains](https://github.com/samuelkassi/walldashcoach/blob/main/docs/PHASE4_RESULTS.md): the turn before a dash, speed lost between dashes and reaching supersonic.
- [The data](https://github.com/samuelkassi/walldashcoach/blob/main/data/README.md): every recorded attempt, without timestamps.
- `tools/`: the scripts behind those write-ups.

Some findings so far: a flip angle of 50 to 60 degrees is the best all-round target, more forward flips gain more speed but make far less often, and a smaller turn between dashes keeps more speed. This is one player's data and shows patterns rather than proven causes.

## Building from source

You need Windows, BakkesMod, and Visual Studio 2022 or its Build Tools with the v143 C++ toolset and a Windows 11 SDK.

```
msbuild WallDashCoach.sln -p:Configuration=Release -p:Platform=x64
```

The build looks for the BakkesMod SDK in the registered installation and falls back to `%APPDATA%\bakkesmod\bakkesmod` if the key is missing. The post-build step copies the plugin into your BakkesMod plugins folder. Then press F6 in game and run `plugin load walldashcoach`.

There are no external DLLs or downloads. A pre-build step, `update_version.ps1`, increases the build number in `version.h`.

### Testing without the game

For the [tests](https://github.com/samuelkassi/walldashcoach/tree/main/tests) and [analysis tools](https://github.com/samuelkassi/walldashcoach/tree/main/tools), use the full repository. The plugin source zip only includes the files needed to build the DLL.

The attempt logic in `src/core` does not depend on the BakkesMod SDK, so it can run on recorded logs. This replays a real 50% speed session and checks the make counts:

```
msbuild tests\ReplayLogs.vcxproj -p:Configuration=Release -p:Platform=x64
build\tests\ReplayLogs.exe tests\data\debug_ticks_50pct.csv --speed 0.5 --expect-left 6/12 --expect-right 10/10 --expect-diagnosis too_early=1
build\tests\ReplayLogs.exe --test-factors
build\tests\ReplayLogs.exe --compare "%APPDATA%\bakkesmod\bakkesmod\data\walldashcoach" --flat
```

## How it was built

Development results are in [`docs/`](https://github.com/samuelkassi/walldashcoach/tree/main/docs/): [Phase 0](https://github.com/samuelkassi/walldashcoach/blob/main/docs/PHASE0_RESULTS.md) proved the measurements, [Phase 1](https://github.com/samuelkassi/walldashcoach/blob/main/docs/PHASE1_RESULTS.md) added attempts, [Phase 2](https://github.com/samuelkassi/walldashcoach/blob/main/docs/PHASE2_RESULTS.md) added the overlay, [Phase 3](https://github.com/samuelkassi/walldashcoach/blob/main/docs/CALIBRATION.md) set the bands from data, and [Phase 4](https://github.com/samuelkassi/walldashcoach/blob/main/docs/PHASE4_RESULTS.md) added chains.

## Credits

Inspired by SpeedFlipTrainer, Fast Aerial Trainer, and ababab's earlier Wall Dash Trainer (https://bakkesplugins.com/plugin/556), which times your two jump presses.

## Licence

MIT, see [LICENSE](LICENSE). Third-party code is listed in [THIRD_PARTY.md](THIRD_PARTY.md).
