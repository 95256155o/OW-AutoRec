# OW AutoRec

[简体中文](README.zh-CN.md) · [Download for Windows](https://github.com/95256155o/OW-AutoRec/releases/latest) · [Build from source](#build-from-source)

**Finish a match, open a file, see what you saw.** OW AutoRec is a lightweight OBS plugin that records your Overwatch matches on Windows. It watches for the start of a match, records through side switches and overtime, and saves a local video when the result appears.

## Why I built it

After a close game, I usually have one question. Did I push too far, or did I just miss the moment my team backed out?

Overwatch’s replay viewer is great for that. I can move the camera, follow a teammate, and see how the whole fight unfolded. But by the time I’ve decided whether to load the replay and find the fight, I’m often already in the next queue.

I wanted the easiest possible way to take a second look. Sometimes all it takes is watching the ten seconds before a death, with the same field of view and the same audio cues I had during the match. If I can spot one thing I’d do differently next time, that was worth it.

I think every competitive game could use a simple recorder that stays out of the way and leaves you in control of your files. I started with Overwatch. **That’s the only game this version detects.**

## Get started

You’ll need Windows 11 x64, [OBS Studio 32.x](https://github.com/obsproject/obs-studio/releases) installed locally, an NVIDIA GPU with NVENC, and Windows OCR for English or Simplified Chinese.

1. Download **OW-AutoRec-Windows-x64.zip** from the [latest release](https://github.com/95256155o/OW-AutoRec/releases/latest) and extract it to a writable folder. The GitHub source archive requires a build.
2. Exit other OBS instances. Run **Start-English.cmd** or **Start-Chinese.cmd**. The first launch copies about 100 MB from your installed OBS into a dedicated portable folder.
3. Play as usual. The console shows when the plugin is ready, when it sees the game, and when OBS confirms **Recording**. You can minimize it.
4. Open **Recordings** to watch your match. A filename like `OW-2026-12-25_20-15-00_WIN.mkv` includes the start time and result. The other labels are `LOSS`, `DRAW`, and `UNKNOWN`. An unreadable result won’t discard the recording.

To switch interface languages, exit the dedicated OBS instance from the system tray and run the other launcher. You can use an English interface with a Chinese game, or vice versa. The default checks both installed OCR languages.

## Controls

| What you want to do | How |
| --- | --- |
| Stop and save a recording started by AutoRec | **Ctrl + Alt + F9** while recording. If the shortcut is unavailable, use **Stop Recording** in OBS. |
| Start halfway through a match | Open OBS from the tray, then **Tools → OW AutoRec → Start now**. |
| Pause automatic starts | Select **Pause auto** between matches. |
| Reopen the hidden panel | Choose **Tools → OW AutoRec**. If Overwatch is already running at launch, the panel starts hidden. |
| Quit | Exit the dedicated OBS instance from the tray. Closing the panel just hides it. |

AutoRec looks for map voting, hero selection and setup screens. A result must be detected twice before recording stops. There is no extra delay by default. Missed results can leave a recording running until a postgame screen, a return to queue, the next map vote, 90 seconds without video, or the time limit. Check the console if a patch changes the game UI.

## What runs on your PC

- OBS Game Capture targets `Overwatch.exe` and its application audio. The default scene has no desktop or microphone source. In-game voice chat and visible player names may be present in the recording.
- The plugin samples small frames inside OBS and runs Windows OCR and image analysis locally. It doesn’t upload your video or save detection screenshots. OBS itself may check for service updates.
- The preset uses 1080p60, NVENC H.264, AAC and MKV. The plugin needs no account, cloud service, Python runtime or WebSocket server. Performance depends on GPU headroom.
- The launcher rebuilds the dedicated configuration in `runtime/`. Keep your own OBS scenes elsewhere. Recordings are never automatically pruned, so check free space.
- The Windows build is unsigned. The source is included, and a SHA-256 checksum is provided with the release. You can also build it yourself.

## Optional settings

```bat
Start.cmd -UI en -Language auto -Output "D:\Matches" -TailSeconds 0 -LimitMinutes 60
```

`-UI` selects the interface (`en` or `zh`, default `zh`). `-Language` selects game text recognition (`auto`, `en`, `zh`). Use `-OBS` for a custom OBS installation path. You can keep 0–60 seconds after confirmation or set a 5–180 minute cap. Logs are in `runtime/config/obs-studio/logs/`.

## Build from source

Install Visual Studio 2022 Build Tools with the x64 C++ toolchain and Windows SDK 10.0.26100. Run `build.cmd` from the project root. It builds `build/ow-autorec.dll` and runs the match state tests.

[Detection code](src/vision.hpp) · [Banner recognition](src/banner.hpp) · [Recording decisions](src/match.hpp) · [OBS integration](src/plugin.cpp)

For offline regression tests, see [testing notes](TESTING.md). The detector has been checked against one complete English-language defeat recording and synthetic examples. Other UI settings, modes and game updates may behave differently. Reports with the game language, resolution and a timestamp are especially helpful.

[GPL-2.0-or-later](LICENSE). Independent community project, unaffiliated with Blizzard Entertainment or the OBS Project.
