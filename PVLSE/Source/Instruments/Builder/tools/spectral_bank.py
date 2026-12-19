"""Measure sparse complex sinusoidal amplitudes in overlapping windows of each anonymous kick."""
import argparse, csv, io, shutil, struct, warnings, zipfile
import numpy as np
from scipy.io import wavfile

SIZE=1024
HOP=SIZE//2
WINDOW=np.sin(np.pi*(np.arange(SIZE)+.5)/SIZE)
ITEM=np.dtype([('bin','<u2'),('real','<i2'),('imag','<i2')])

def encode(audio, rate):
    if audio.dtype.kind=='u': audio=(audio.astype(float)-128)/128
    elif audio.dtype.kind=='i': audio=audio.astype(float)/2**(audio.dtype.itemsize*8-1)
    if audio.ndim==1: audio=audio[:,None]
    n=len(audio)
    channels=[audio.mean(axis=1)]
    if audio.shape[1]>1 and np.max(np.abs(audio[:,0]-audio[:,1]))>1.e-7:
        channels.append((audio[:,0]-audio[:,1])*.5)
    frames=1+(n+HOP-1)//HOP
    out=io.BytesIO()
    out.write(struct.pack('<4s5I',b'PKS2',rate,n,len(channels),SIZE,frames))
    for channel in channels:
        x=np.pad(channel,(HOP,HOP+SIZE))
        windows=np.lib.stride_tricks.sliding_window_view(x,SIZE)[::HOP][:frames]
        for bins in np.fft.rfft(windows*WINDOW,axis=1):
            energy=bins.real**2+bins.imag**2
            rank=np.argsort(energy)[::-1]
            accum=np.cumsum(energy[rank])
            count=min(240,1+np.searchsorted(accum,accum[-1]*.9998)) if accum[-1]>1e-14 else 0
            indices=np.sort(rank[:count]);chosen=bins[indices]
            scale=max(np.max(np.abs(chosen.real),initial=0),np.max(np.abs(chosen.imag),initial=0))/32760
            out.write(struct.pack('<Hf',count,scale))
            if count:
                data=np.empty(count,dtype=ITEM);data['bin']=indices
                data['real']=np.rint(chosen.real/scale);data['imag']=np.rint(chosen.imag/scale)
                out.write(data.tobytes())
    return out.getvalue()

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('input');parser.add_argument('output')
    args=parser.parse_args();shutil.copyfile(args.input,args.output)
    with zipfile.ZipFile(args.output,'a',compression=zipfile.ZIP_DEFLATED) as bank:
        entries=list(csv.reader(io.StringIO(bank.read('catalog.tsv').decode()),delimiter='\t'))
        for i,row in enumerate(entries):
            with warnings.catch_warnings():
                warnings.simplefilter('ignore');sr,x=wavfile.read(io.BytesIO(bank.read(row[4])))
            bank.writestr('Spectra/'+row[0]+'.pks',encode(x,sr))
            if i%400==0:print(i,len(entries),flush=True)
if __name__=='__main__': main()
