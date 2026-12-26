"""Check the actual muxed recording, not the Lua timer."""
import sys, subprocess as sp
from pathlib import Path
import numpy as np
import cv2

root = Path(sys.argv[1])
fps = int(sys.argv[2])
record = max((root/'capture').glob('*.mkv'),key=lambda p:p.stat().st_mtime)
vid = cv2.VideoCapture(str(record))
assert int(vid.get(cv2.CAP_PROP_FPS)) == fps
assert int(vid.get(cv2.CAP_PROP_FRAME_WIDTH)) == (1280 if fps==30 else 1920)
def audio(path):
    return np.frombuffer(sp.check_output(['ffmpeg','-v','error','-i',str(path),'-ar','48000','-ac','1','-f','f32le','-']),np.float32)
x=audio(record)
print(record,len(x)/48000)
raw=x
if fps==60:
    # Both scenes share a 440 Hz tone. Verify continuity and absence of doubling during the muted transition.
    tone=x[9*48000:13*48000].reshape(-1,4800)
    strength=np.abs(np.fft.rfft(tone)[:,44])/2400
    print('shared tone min/max',strength.min(),strength.max())
    assert strength.min()>.008 and strength.max()/strength.min()<1.3
    spec=np.fft.rfft(x)
    f=np.fft.rfftfreq(len(x),1/48000)
    spec[abs(f-440)<15]=0
    x=np.fft.irfft(spec)
cv2.setNumThreads(2)
frames=[]
while True:
    ok,f=vid.read()
    if not ok:break
    frames.append(cv2.resize(f,(160,90),interpolation=cv2.INTER_AREA))
frames=np.array(frames,dtype=np.float32)
assert len(frames)>25*fps
def check(cond,label):
    if not cond: raise AssertionError(label)
rms=[]
for center in [2,6,10,14,18,22]:
    start=(center-1)*fps
    ref=frames[start]
    delta=np.mean(abs(frames[start:start+2*fps]-ref),axis=(1,2,3))
    pos=start+int(np.argmax(delta>3))
    print('onset',pos/fps,'difference',max(delta))
    check(max(delta)>25,'no blast')
    part=x[(center-1)*48000:(center+3)*48000]
    rms.append(float(np.std(part)))
    # Detect above the known tone's peak, before the non-causal FFT notch.
    transient=raw[(center-1)*48000:(center+3)*48000]
    onset=np.argmax(abs(transient)>.03)/48000+center-1
    print('sound',onset,rms[-1])
    if center in (2,6,18): check(abs(onset-pos/fps)<.12,'sound timing')
    if center==2:
        first=pos
        final=frames[pos+3*fps]
        check(np.mean(abs(final-ref))>15,'no scene change')
    else:
        check(np.mean(abs(frames[pos+3*fps]-(final if center%8==2 else frames[fps])))<4,'wrong destination')
    for tick in [22,31,43]:
        check(np.mean(abs(frames[pos+round(tick*fps/30)]-frames[first+round(tick*fps/30)]))<17,'background leak')
print('rms',rms)
check(rms[0]>.01 and .45<rms[1]/rms[0]<.55 and rms[2]<(.0005 if fps==60 else .0001),'gain')
check(.085<rms[4]/rms[0]<.115,'monitor and output gain')
check(max(rms[3],rms[5])<(.0005 if fps==60 else .0001),'monitor only or zero volume leaked')
if fps==60:
    for center in (14,22):
        tone=raw[(center-1)*48000:(center+3)*48000].reshape(-1,4800)
        strength=np.abs(np.fft.rfft(tone)[:,44])/2400
        check(strength.min()>.008 and strength.max()/strength.min()<1.3,'scene audio interrupted')
if len(sys.argv)>3:
    golden=cv2.VideoCapture(sys.argv[3])
    ref=[]
    while True:
        ok,f=golden.read()
        if not ok: break
        ref.append(cv2.resize(f,(160,90),interpolation=cv2.INTER_AREA))
    errors=[(np.abs(frames[first+d:first+d+fps*3:fps//30]-ref).mean(),d) for d in range(-3,3)]
    print('reference mean absolute error, offset',min(errors))
    check(min(errors)[0]<10,'reference differs')
