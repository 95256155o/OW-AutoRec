# Offline checks

Run `build.cmd` from the project root first. This compiles the plugin and runs state checks for manual recordings, switching sides, end confirmation, signal loss and timeouts. No OBS window is needed.

| Command | Coverage |
| --- | --- |
| `python tests/fixture.py` | English and Chinese UI cues and negative examples. Requires Pillow and FFmpeg. |
| `python tests/colours.py` | Ten generated win/loss banner variants. Requires Pillow, NumPy and OpenCV. |
| `python tests/replay.py game.mkv LOSS 801 805` | Check that a local recording triggers a stop inside the specified interval in seconds. Requires FFmpeg. |
| `python tests/phase.py game.mkv 800 LOSS` | Check sampling offsets on an eight-second clip starting at 800 seconds. Requires FFmpeg. |

Replace the example video path and times with your own. The video tests use local frames and do not start OBS. The replay test starts in an active recording state.

On one 60 fps English Overwatch match, a 400 ms sampling interval produced 2,234 frames. The detector signaled a loss and stopped around 13:23, with no earlier stop. The shape detector also found the result at all 24 starting offsets tested at that interval. These are different samples of **one match**, not an accuracy estimate across matches.

Live recording, audio routing, hotkey availability and frame rate under load depend on the Windows and OBS setup. Test them outside a competitive match. Keep private recordings and unredacted logs out of bug reports.
