"""Prepare a dedicated portable OBS copy. No desktop, microphone or network sources."""
import sys, json
from pathlib import Path
import numpy as np
import cv2 as c
W,H=1280,720
def rgb(h):return tuple(bytes.fromhex(h)[::-1])
def landscape(n):
 rng=np.random.default_rng(n)
 colors=('301948 9d3b69 ffa262 ffc67b cc6160 893458 492445 251836 160f29' if not n else '070d2a 143363 297fa0 94e3cf 346789 23476d 142a50 0a1935 050d20').split()
 p=[rgb(x) for x in colors]
 Y,X=np.mgrid[:H,:W];img=np.stack([np.interp(Y,[0,240,400,490,719],[k[j] for k in p[:5]]) for j in range(3)],2)
 x,y=(890,225) if n else (367,312)
 img+=np.exp(-((X-x)**2+(Y-y)**2)/46000)[:,:,None]*np.array([42,37,10] if n else [6,64,86])
 if n:
  for a,b in rng.integers([0,0],[1280,360],(410,2)):c.circle(img,(int(a),int(b)),int(rng.choice([0,0,1])),(210,230,230))
 c.circle(img,(x,y),65 if n else 94,rgb('dbffff' if n else 'fff3bb'),-1)
 for j in range(4):
  v=np.arange(W);r=360+j*58+55*np.sin(v*.006+j*2+n)+32*np.cos(v*.013+j+n)+25*np.sin(v*.002)
  for period in [120,48,15,4]:r+=np.interp(v,np.arange(0,W+period,period),rng.normal(0,period**.67,len(np.arange(0,W+period,period))))
  pts=np.column_stack((v,r)).astype(np.int32)
  c.fillPoly(img,[np.vstack((pts,[[1279,720],[0,720]])).astype(np.int32)],p[j+4])
  if j>=2:
   for a,b in pts[::5]:
    h=int(rng.integers(8,28)*(j-1));c.fillConvexPoly(img,np.int32([[a,b-h],[a-h//6,b+5],[a+h//6,b+5]]),p[j+4])
 for a in rng.integers(0,1280,85):
  h=int((abs(a-610)/670)**3*430+rng.integers(30,130))
  for b in range(12):
   w=int(h*(.025+b*.012));t=int(720-h+b*.074*h)
   c.fillConvexPoly(img,np.int32([[a,t],[a-w,t+h*.25],[a+w,t+h*.25]]),p[8])
 return np.clip(img,0,255).astype('uint8')

root=Path(sys.argv[1]).resolve()
w,h,fps=map(int,sys.argv[2:])
if not (root/'bin/64bit/obs64.exe').is_file() or not (root/'portable_mode.txt').exists():
    raise SystemExit("Expected a test-only portable OBS directory")
out=root/'capture'
out.mkdir(exist_ok=True)
config=root/'config/obs-studio'
def write(p,body):
    path=config/p
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_text(body,encoding='utf-8')
write('user.ini','''[General]
FirstRun=true
[Basic]
Profile=ExplosionTest
ProfileDir=ExplosionTest
SceneCollection=ExplosionTest
SceneCollectionFile=ExplosionTest
[BasicWindow]
WarnBeforeStoppingRecord=false
''')
write('basic/profiles/ExplosionTest/basic.ini',f'''[General]
Name=ExplosionTest
[Video]
BaseCX={w}
BaseCY={h}
OutputCX={w}
OutputCY={h}
FPSType=0
FPSCommon={fps}
[Audio]
SampleRate={48000 if fps==30 else 44100}
ChannelSetup=Stereo
[Output]
Mode=Simple
[SimpleOutput]
FilePath={out.as_posix()}
RecFormat2=mkv
RecEncoder=x264
RecQuality=HQ
''')
sources=[]
if fps==60:
    import wave
    tone=out/'tone.wav'
    with wave.open(str(tone),'wb') as wav:
        wav.setparams((1,2,44100,0,'NONE','NONE'))
        wav.writeframes((500*np.sin(np.arange(44100*25)*2*np.pi*440/44100)).astype('<i2').tobytes())
    sources.append(dict(name='Shared tone',id='ffmpeg_source',settings=dict(local_file=tone.as_posix(),is_local_file=True,looping=True)))

for n,name in enumerate(['Day','Night']):
    img=out/(name+'.png')
    c.imwrite(str(img),c.resize(landscape(n),(w,h)))
    sources += [dict(name=name+'Img',id='image_source',settings=dict(file=img.as_posix())),
                dict(name=name,id='scene',settings=dict(items=[dict(name=name+'Img',visible=True,id=1)]))]
    if fps==60:
        sources[-1]['settings']['items'].append(dict(name='Shared tone',visible=True,id=2))
project=dict(name='ExplosionTest',current_scene='Day',current_program_scene='Day',
             sources=sources,scene_order=[dict(name='Day'),dict(name='Night')],
             transitions=[dict(name='Explosion',id='explosion_transition',settings={})],
             current_transition='Explosion',transition_duration=300,
             modules={'scripts-tool':[dict(path=Path(__file__).with_name('record.lua').resolve().as_posix(),settings={})]})
write('basic/scenes/ExplosionTest.json',json.dumps(project))
