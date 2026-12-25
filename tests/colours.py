from PIL import Image,ImageDraw,ImageFont
import numpy as np,cv2 as cv,subprocess
f=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',100)
args=[]
for word in ['VICTORY','DEFEAT']:
 for col in ['#ffc924','#fefa36','#f82322','#34caff','#ffffff']:
  im=Image.new('RGB',(700,150),'#101821');d=ImageDraw.Draw(im)
  d.text((350,75),word,font=f,fill=col,anchor='mm')
  a=cv.cvtColor(np.array(im),cv.COLOR_RGB2BGR)
  im=cv.warpAffine(a,np.float32([[.51,-.245,320],[0,1,194]]),(960,540),borderValue=(33,24,16))
  name='build/variant%d.bgra'%len(args)
  cv.cvtColor(im,cv.COLOR_BGR2BGRA).tofile(name)
  args.append(name)
out=subprocess.check_output(['build/check.exe',*args],text=True).splitlines()[1:]
assert [line.split('recording=')[-1] for line in out]==['WIN']*5+['LOSS']*5,out
print('All 10 colour variants passed.')
