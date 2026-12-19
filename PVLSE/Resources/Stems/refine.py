"""Non-generative, additive corrections to already separated, aligned float WAVs."""
import hashlib,json,os,re,shutil
import numpy as np
from scipy import fft,signal
from scipy.io import wavfile

def refine(job,j,store):
    cache=job.parent/'cache'
    def locate(key):
        if not re.fullmatch('[a-f0-9]{64}',key):raise ValueError('Invalid cache key')
        return cache/key
    parent=locate(j['parent']);manifest=json.loads((parent/'result.json').read_text())
    target=j['target'];sink=j['sink'];files=manifest['files']
    if target not in files or sink not in files or target==sink:raise ValueError('Invalid source pair')
    rate,v=wavfile.read(parent/(target+'.wav'));_,other=wavfile.read(parent/(sink+'.wav'))
    a=max(0,round(float(j['a'])*rate));b=min(len(v),round(float(j['b'])*rate))
    if a>=b:raise ValueError('Empty region')
    if v.ndim==1:v=v[:,None];other=other[:,None]
    span=b-a;fade=min(span//2,max(1,round(.025*rate)))
    mask=np.ones(span,dtype='f')
    if fade>1:
        edge=(.5-.5*np.cos(np.linspace(0,np.pi,fade))).astype('f')
        if a>0:mask[:fade]=edge
        if b<len(v):mask[-fade:]=edge[::-1]
    if j['op']=='patch':
        donor=locate(j['donor']);doc=json.loads((donor/'result.json').read_text())
        if doc['effective_wav_sha256']!=manifest['effective_wav_sha256'] or target not in doc['files']:raise ValueError('Both slots must use the same effective audio and stem')
        _,candidate=wavfile.read(donor/(target+'.wav'),mmap=True)
        candidate=candidate.reshape(len(v),-1)
        delta=(candidate[a:b]-v[a:b])*mask[:,None]
    elif j['op']=='transfer':
        low,high=float(j['low']),float(j['high'])
        if not 0<=low<high<=rate*.5:raise ValueError('Frequency range is outside source Nyquist')
        # Apply a smooth frequency selection to full-context STFT frames, then
        # subtract what is sent. No EQ is relabelled as a new instrument.
        n=2048;hop=512;win=signal.windows.hann(n,sym=False).astype('f')
        freqs=fft.rfftfreq(n,1./rate);feather=max(rate/n, min(80.,(high-low)*.15))
        filt=np.minimum(np.clip((freqs-low+feather)/feather,0,1),np.clip((high+feather-freqs)/feather,0,1)).astype('f')
        left=max(0,a-n);right=min(len(v),b+n)
        audio=np.pad(v[left:right],((n,n),(0,0)))
        out=np.zeros_like(audio);den=np.zeros(len(audio),'f')
        for k in range(0,len(audio)-n+1,hop):
            z=fft.rfft(audio[k:k+n]*win[:,None],axis=0)*filt[:,None]
            out[k:k+n]+=fft.irfft(z,n=n,axis=0)*win[:,None];den[k:k+n]+=win**2
        sl=slice(n+a-left,n+b-left);delta=-out[sl]/np.maximum(den[sl,None],1e-10)*mask[:,None]
    else:raise ValueError('Invalid edit')
    parameters={k:j[k] for k in ['op','parent','target','sink','a','b','low','high','donor'] if k in j}
    key=hashlib.sha256(json.dumps(['stem-edits-v1',parameters],sort_keys=True).encode()).hexdigest()
    dest=locate(key);tmp=job/'working';cached=dest.is_dir()
    if not cached:
        tmp.mkdir()
        for name in files:
            if name in (target,sink):
                x=v if name==target else other
                x[a:b]+=delta if name==target else -delta
                wavfile.write(tmp/(name+'.wav'),rate,x.astype('f'))
            else:shutil.copy2(parent/(name+'.wav'),tmp/(name+'.wav'))
        store(tmp/'result.json',{**manifest,'edit':parameters})
        try:os.rename(tmp,dest)
        except OSError:
            if not dest.is_dir():raise
            shutil.rmtree(tmp)
    store(job/'done.json',{'schema':1,'key':key,'files':files,'cached':cached})
