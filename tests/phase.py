"""Check every 400ms sampler offset on a 60fps result clip using the native shape detector.
Usage: python tests/phase.py game.mkv 800 LOSS. Needs FFmpeg and a compiled check.exe.
"""
from pathlib import Path
import subprocess,sys,os
exe=Path(__file__).resolve().parents[1]/'build'/os.environ.get('OW_CHECK','check.exe')
start=float(sys.argv[2])
with subprocess.Popen(['ffmpeg','-nostdin','-loglevel','error','-threads','2','-ss',str(start),'-i',sys.argv[1],
    '-t','8','-an','-filter_threads','1','-vf','fps=60,scale=960:540','-pix_fmt','bgra','-f','rawvideo','-'],
    stdout=subprocess.PIPE) as video:
    output=subprocess.check_output([str(exe),'--shapes'],stdin=video.stdout,text=True)
    assert video.wait()==0
events={int(r[0]):r[1] for r in (line.split() for line in output.splitlines()) if r[0].isdigit()}
assert events and set(events.values())=={sys.argv[3]},set(events.values())
print('first / last detection:',start+min(events)/60,start+max(events)/60,'hits',len(events))
for step in [24,25,26,27,28,29,30,36,42]:
    ends=[]
    for offset in range(step):
        for i in range(offset+step,480,step):
            if i in events and i-step in events:
                ends.append(i/60+start)
                break
    print('interval %.3fs: %d/%d, stop %.3f to %.3f'%(step/60,len(ends),step,min(ends),max(ends)))
    assert len(ends)==step
