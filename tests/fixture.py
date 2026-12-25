"""Create synthetic local test frames and a two-match source. Needs Pillow and FFmpeg."""
from pathlib import Path
import subprocess
import os
from PIL import Image, ImageDraw, ImageFont

out = Path(__file__).resolve().parents[1] / 'build'
fonts = Path(os.environ['WINDIR']) / 'Fonts'
cases = [
    ('FINDING GAME', 3, 30, 'white', 'LOBBY'),
    ('VOTE FOR A MAP', 4, 38, 'white', 'MAP'),
    ('OVERTIME', 3, 30, '#ff8800', 'NONE'),
    ('ROUND COMPLETE', 2, 50, 'white', 'NONE'),
    ('ASSEMBLE YOUR TEAM', 3, 34, 'white', 'START'),
    ('VICTORY!', 3, 85, '#ffc62a', 'WIN'),
    ('PLAY OF THE GAME', 4, 35, 'white', 'POST'),
    ('地图投票', 4, 42, 'white', 'MAP'),
    ('准备进攻', 3, 36, 'white', 'START'),
    ('加时', 3, 28, '#ffa235', 'NONE'),
    ('战败', 3, 72, '#ff4242', 'LOSS'),
    ('正在搜索比赛', 4, 30, 'white', 'LOBBY'),
    ('DRAW', 1, 76, 'white', 'DRAW'),
    ('DEFEAT', 1, 80, '#ff3434', 'LOSS'),
    ('胜利', 1, 82, '#ffdb23', 'WIN'),
    ('平局', 1, 75, 'white', 'DRAW'),
]
files = []
with subprocess.Popen(['ffmpeg','-loglevel','error','-y','-f','rawvideo','-pix_fmt','bgra',
    '-s','960x540','-r','5','-i','-','-f','lavfi','-i','anullsrc=r=48000:cl=stereo',
    '-shortest','-c:v','libx264','-pix_fmt','yuv420p','-preset','veryfast','-c:a','aac',
    str(out/'demo.mp4')],stdin=subprocess.PIPE) as enc:
    for i,(text,dur,size,color,cue) in enumerate(cases):
        img=Image.new('RGB',(960,540),'#152033')
        draw=ImageDraw.Draw(img)
        for x in range(6):
            draw.rectangle((x*165,350,x*165+146,520),fill='#2e4560')
        font=ImageFont.truetype(str(fonts/('arialbi.ttf' if text.isascii() else 'msyhbd.ttc')), size)
        draw.text((480,234 if size>46 else 68),text,fill=color,font=font,anchor='mm')
        raw=img.convert('RGBA').tobytes('raw','BGRA')
        path=out/f'frame-{i}.bgra'
        path.write_bytes(raw)
        files.append(str(path))
        if i<12:
            for _ in range(dur*5):
                enc.stdin.write(raw)
    enc.stdin.close()
    assert enc.wait()==0
lines=subprocess.check_output([str(out/'check.exe'),*files],text=True).splitlines()[1:]
print('\n'.join(lines))
assert len(lines)==len(cases)
for line,case in zip(lines,cases):
    assert '='+case[-1] in line, (line,case)
