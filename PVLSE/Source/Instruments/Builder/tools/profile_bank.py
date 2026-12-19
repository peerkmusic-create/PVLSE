"""Measure kick contour, spectral balance and pitch trajectory from every anonymous factory WAV."""
import argparse, csv, io, warnings, zipfile
import numpy as np
from pathlib import Path
from scipy.io import wavfile
from scipy.signal import butter,sosfilt,resample_poly,correlate,find_peaks
from math import gcd
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("input",type=Path,help="Banco con catalog.tsv y sus WAV.")
parser.add_argument("output",type=Path,help="Banco nuevo con perfiles actualizados.")
args=parser.parse_args()
src,dst=args.input,args.output
if src.resolve()==dst.resolve():
 parser.error("El destino debe ser un archivo distinto.")
def features(x,sr):
 x=x.astype(float) if x.dtype.kind=='f' else ((x.astype(float)-128)/128 if x.dtype.kind=='u' else x.astype(float)/2**(x.dtype.itemsize*8-1))
 mono=x.mean(axis=1) if x.ndim==2 else x
 if max(abs(mono),default=0)<.00001 and x.ndim==2: mono=x[:,0]
 g=gcd(int(sr),12000); a=resample_poly(mono,12000//g,int(sr)//g);sr=12000
 pk=np.max(np.abs(a)); a=a/max(1e-8,pk)
 above=np.flatnonzero(abs(a)>.014)
 if not len(above): a=np.zeros(600);above=np.array([0,599])
 a=a[above[0]:above[-1]+1]; dur=np.clip(len(a)/sr,.05,2.4);a=a[:int(dur*sr)]; t=np.arange(len(a))/sr
 band=lambda cutoff:sosfilt(butter(3,cutoff,fs=sr,output='sos'),a)
 lo=band(155); mid=band(1400);hi=a-mid
 def fundamental(start,stop,default):
  z=lo[int(start*sr):int(stop*sr):2];rate=sr/2
  if len(z)<80:return default
  z=z-np.mean(z);v=correlate(z,z,mode='full',method='fft')[len(z)-1:]
  aa,bb=24,min(len(z)//2,202)
  if bb<=aa:return default
  peaks=find_peaks(v[aa:bb])[0]+aa
  if not len(peaks) or v[peaks].max()<=0:return default
  k=peaks[np.flatnonzero(v[peaks]>=v[peaks].max()*.90)[0]]
  return rate/k if v[k]>.12*v[0] else default
 base=fundamental(.055,min(.32,dur),50)
 head=fundamental(.001,min(.09,dur),base*2)
 rms=lambda v: np.sqrt(np.mean(v*v)+1e-12) if len(v) else 0
 # Coarse envelopes and energy fractions only, without spectral phase or waveform data.
 def env(v):
  cuts=np.linspace(0,len(v),25,dtype=int); e=np.array([rms(v[i:j]) for i,j in zip(cuts,cuts[1:])]);return list(e/max(.005,max(e)))
 e=env(a)
 low=np.clip(rms(lo)/max(rms(a),.001),0,1.3); high=np.clip(rms(hi[:360])/max(rms(a[:360]),.001),0,1.4)
 grit=np.clip(rms(mid-lo)/max(rms(a),.001),0,1)
 late=np.clip(rms(a[len(a)//2:])/max(.001,rms(a[:max(1,len(a)//2)])),0,1)
 return [dur,base,head,low,high,grit,late]+e+env(hi)
with zipfile.ZipFile(src) as z, zipfile.ZipFile(dst,'x',compression=zipfile.ZIP_DEFLATED) as output:
 for entry in z.infolist():
  if entry.filename!='profiles.tsv':
   output.writestr(entry,z.read(entry))
 rows=list(csv.reader(io.StringIO(z.read('catalog.tsv').decode()),delimiter='\t'));out=io.StringIO();w=csv.writer(out,delimiter='\t',lineterminator='\n')
 for row in rows:
  with warnings.catch_warnings():
   warnings.simplefilter('ignore');sr,x=wavfile.read(io.BytesIO(z.read(row[4])))
  w.writerow([row[0],row[11],row[1],row[3]]+[f'{v:.6f}' for v in features(x,sr)])
 output.writestr('profiles.tsv',out.getvalue())
print(len(rows),'profiles',flush=True)
