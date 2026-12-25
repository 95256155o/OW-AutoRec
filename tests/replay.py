"""Offline stop regression using a local recording, without launching OBS.
python tests/replay.py video.mkv LOSS 801 805
"""
from pathlib import Path
import sys
import subprocess

root=Path(__file__).resolve().parents[1]
_,recording,expected,left,right=sys.argv
with subprocess.Popen(['ffmpeg','-nostdin','-loglevel','error','-threads','3','-i',recording,
    '-an','-filter_threads','1','-vf','fps=5/2,scale=960:540','-pix_fmt','bgra','-f','rawvideo','-'],
    stdout=subprocess.PIPE) as video:
    output=subprocess.check_output([str(root/'build/check.exe'),'--stream'],stdin=video.stdout,text=True)
    assert video.wait()==0
stops=[line.split() for line in output.splitlines() if line.endswith(' STOP')]
print(output)
assert len(stops)==1,stops
index,cue,_=stops[0]
assert cue==expected and float(left)<=int(index)*.4+.2<=float(right),stops
