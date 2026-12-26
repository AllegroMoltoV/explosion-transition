"""Bake the approved CC0 explosion layers. No OBS or comparison backgrounds are embedded."""
import hashlib
from pathlib import Path
import subprocess as sp
import sys


import cv2 as c
import numpy as np

archive, directory = map(Path, sys.argv[1:])
approved = Path(__file__).with_name("overload.m4a")
if hashlib.sha256(approved.read_bytes()).hexdigest() != "40f385f8e4e77c472fdad33fcf926818dad603937c89e7c8af22dedae5b79315":
    raise ValueError("Expected the approved E-overload reference")
directory.mkdir(parents=True, exist_ok=True)
W, H = 1280, 720

def frame(i):
    raw = sp.check_output(['ffmpeg','-v','error','-i',str(archive/f'explosion02HD-frame{i:03d}.exr'),'-pix_fmt','gbrapf32le','-f','rawvideo','-'])
    return np.frombuffer(raw,np.float32).reshape(4,800,800)[[1,0,2,3]].transpose(1,2,0)

def smooth(x):
 x=np.clip(x,0,1);return x*x*(3-2*x)
def render(k):
 if k==0 or k>=88:return np.zeros((360,640,4),np.uint8)

 t=k/30
 i=round(np.interp(k,[0,6,15,45,89],[2,10,18,38,75]))
 size=np.interp(k,[0,4,10,17,45,89],[530,275,193,185,227,300])
 cy=np.interp(k,[0,25,89],[502,500,380])
 s=W/size
 M=np.float32([[s,0,640-404*s],[0,s,360-cy*s]])
 f=c.warpAffine(frame(i),M,(W,H),flags=c.INTER_CUBIC)
 a=np.clip(f[:,:,3:],0,1)
 exposure=np.interp(i,[2,10,20,35,47,75],[.055,.048,.12,.54,1.6,2.5])
 fire=np.maximum(f[:,:,:3]-.03*(1-a),0)*np.float32([.24,.59,1.12])*np.float32(exposure)
 fire=(fire/(1+fire))**.55*255
 v=smooth((t-1.5)/1.46)
 # Store additive RGB separately from the residual background weight.
 if k<16:
    residual=(1-a)*(1-smooth((k-8)/7))
 else:
    residual=np.full_like(a,v)
    fire*=1-v
 layer=np.concatenate([fire[:,:,::-1],255*residual],axis=2)
 return c.resize(np.clip(layer,0,255).astype(np.uint8),(640,360),interpolation=c.INTER_AREA)

with (directory/'explosion.rgba').open('wb') as out:
    for k in range(90):
        out.write(render(k).tobytes())
pcm=sp.check_output(['ffmpeg','-loglevel','error','-i',str(approved),'-ar','48000','-ac','2','-f','s16le','-'])
size=144000*4
if len(pcm)<size:
    raise ValueError('Truncated audio')
sp.run(['ffmpeg','-v','error','-y','-f','s16le','-ar','48000','-ac','2','-i','pipe:0',str(directory/'overload.wav')],input=pcm[:size],check=True)
