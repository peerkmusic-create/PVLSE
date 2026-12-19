"""Offline PVLSE stem worker. One immutable float WAV and one local request per job."""
import os
for k in ('OPENBLAS_NUM_THREADS','OMP_NUM_THREADS','MKL_NUM_THREADS'):
    os.environ[k]='1'
import argparse, hashlib, json, math, shutil, sys, tempfile, time
from pathlib import Path
import numpy as np
from scipy import fft, signal
from scipy.io import wavfile
import onnxruntime as ort

BASE=Path(__file__).resolve().parent
sys.path.insert(0,str(BASE))
REG=json.loads((BASE/'models.json').read_text('utf-8'))

def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()

def store(path,value):
    temp=path.with_suffix('.partial')
    temp.write_text(json.dumps(value,ensure_ascii=False),encoding='utf-8')
    os.replace(temp,path)

def rate_convert(x,a,b):
    if a==b:return x
    g=math.gcd(a,b)
    return signal.resample_poly(x,b//g,a//g,axis=0,window=('kaiser',9.)).astype('float32')

def pack(x,model,win,scale):
    n,h,t=model['fft'],model['hop'],model['frames']
    x=np.pad(x,((0,max(0,(t-1)*h-len(x))),(0,0)))
    x=np.pad(x,((n//2,n//2),(0,0)),mode='reflect')
    frames=np.lib.stride_tricks.sliding_window_view(x,n,axis=0)[::h][:t]
    z=fft.rfft(frames*win,axis=-1)*scale
    return np.ascontiguousarray(np.stack((z.real,z.imag),axis=2).transpose(1,2,3,0).reshape(1,4,n//2+1,t),dtype=np.float32)

def unpack(planes,m,win,scale):
    n,h,t=m['fft'],m['hop'],m['frames']
    spectrum=(planes[0::2]+1j*planes[1::2]).transpose(2,0,1)/scale
    blocks=fft.irfft(spectrum,n=n,axis=-1)*win
    total=(t-1)*h+n
    out=np.zeros((total,2),np.float32)
    envelope=np.zeros(total,np.float32)
    for i,block in enumerate(blocks):
        a=i*h;out[a:a+n]+=block.T;envelope[a:a+n]+=win**2
    sl=slice(n//2,n//2+m['segment'])
    return out[sl]/np.maximum(envelope[sl,None],1e-12)

def infer(x,model_id,m,scope,session,targets,on_progress):
    n,h,L=m['fft'],m['hop'],m['segment']
    sc=model_id=='scnet'
    win=np.ones(n,np.float32) if sc else signal.windows.hann(n,sym=False).astype('float32')
    scale=1/math.sqrt(n) if sc else 1.
    avg=0.;std=1.
    if sc:
        mono=x.mean(axis=1,dtype=np.float64);avg=mono.mean()
        std=(mono.std(ddof=1) if len(mono)>1 else 0.)+1e-8
        # The published normalization is ill-conditioned for exact antiphase stereo.
        if std<1e-7:std=max(float(np.sqrt(np.mean(np.square(x,dtype=np.float64)))),1e-8)
        x=((x-avg)/std).astype('float32')
    N=len(x)
    stride=max(1,int(L*(0.5 if scope=='fast' and sc else m['stride'])))
    border=L-stride if N>2*(L-stride) else 0
    if border:x=np.pad(x,((border,border),(0,0)),mode='reflect')
    M=len(x); starts=list(range(0,max(1,M-L+stride),stride))
    fade=L//10
    sums={k:np.zeros((M,2),np.float32) for k in targets}
    weights=np.zeros(M,np.float32)
    for i,a in enumerate(starts):
        size=min(L,M-a);chunk=x[a:a+size]
        if len(chunk)<L:chunk=np.pad(chunk,((0,L-size),(0,0)),mode='reflect' if size>L//2 else 'constant')
        data=session.run(None,{'mix_spec':pack(chunk,m,win,scale)})[0][0]
        if not np.isfinite(data).all():raise ValueError('Non-finite model output')
        blend=np.ones(L,np.float32)
        if i:blend[:fade]=np.linspace(0,1,fade)
        if i+1<len(starts):blend[-fade:]=np.linspace(1,0,fade)
        for k in targets:
            idx=m['sources'].index(k)*4
            sums[k][a:a+size]+=unpack(data[idx:idx+4],m,win,scale)[:size]*blend[:size,None]
        weights[a:a+size]+=blend[:size]
        on_progress(i+1,len(starts))
    sl=slice(border,border+N)
    if np.min(weights[sl])<=0:raise ValueError('Window coverage')
    return {k:v[sl]/weights[sl,None]*std for k,v in sums.items()}

def main(job,models):
    j=json.loads((job/'request.json').read_text('utf-8-sig'))
    if j['schema']!=1: raise ValueError('Invalid job version')
    if j.get('op') in ('patch','transfer'):
        from refine import refine
        refine(job,j,store)
        return
    m=REG['models'][j['model']];requested=j['sources']
    if not requested or len(set(requested))!=len(requested) or not set(requested)<=set(m['sources']):raise ValueError('Invalid target')
    audio=job/'input.wav'; model=models/m['filename']
    if not model.is_file():raise ValueError('Falta el paquete '+j['model'])
    if digest(model)!=m['sha256']:raise ValueError('El modelo no supera la verificación SHA-256')
    started=time.perf_counter(); rate,original=wavfile.read(audio,mmap=True)
    if original.ndim==1:original=original[:,None]
    if original.ndim!=2 or original.shape[1] not in (1,2) or original.dtype!=np.float32:raise ValueError('Expected mono/stereo float32 WAV')
    if not 8000<=rate<=192000 or not len(original) or not np.isfinite(original).all():raise ValueError('Invalid audio')
    # Bound peak allocations before converting a full range.
    if len(original)*44100/rate*(len(requested)+5)*16>1400000000:raise ValueError('Intervalo demasiado largo. Divide el rango.')
    source_hash=digest(audio)
    info={'pipeline':REG['pipeline'],'model':j['model'],'model_sha256':m['sha256'],'sources':requested,'quality':j['quality'],'effective_wav_sha256':source_hash,'range':j.get('range',{}),'ort':ort.__version__}
    key=hashlib.sha256(json.dumps(info,sort_keys=True).encode()).hexdigest()
    root=job.parent/'cache';root.mkdir(exist_ok=True)
    target=root/key
    def completed(cache):
        manifest=json.loads((target/'result.json').read_text())
        if not all((target/(k+'.wav')).is_file() for k in manifest['files']):raise ValueError('Incomplete stem cache')
        store(job/'done.json',{'schema':1,'key':key,'files':manifest['files'],'cached':cache,'seconds':time.perf_counter()-started})
    if target.is_dir():completed(True);return
    temp=job/'working';temp.mkdir()
    x=rate_convert(original,rate,44100)
    if x.shape[1]==1:x=np.repeat(x,2,axis=1)
    opts=ort.SessionOptions();opts.intra_op_num_threads=min(3,os.cpu_count() or 1);opts.inter_op_num_threads=1
    opts.enable_mem_pattern=False;opts.enable_cpu_mem_arena=False
    opts.add_session_config_entry('session.intra_op.allow_spinning','0')
    session=ort.InferenceSession(str(model),sess_options=opts,providers=['CPUExecutionProvider'])
    def progress(i,total):store(job/'progress.json',{'done':i,'total':total})
    outputs=infer(x,j['model'],m,j['quality'],session,requested,progress)
    residual=original.astype('float64')
    for k,data in outputs.items():
        data=rate_convert(data,44100,rate)[:len(original)]
        if len(data)<len(original):data=np.pad(data,((0,len(original)-len(data)),(0,0)))
        if original.shape[1]==1:data=data.mean(axis=1,keepdims=True)
        data=np.asarray(data,dtype=np.float32)
        wavfile.write(temp/(k+'.wav'),rate,data);residual-=data
    extra='instrumental' if requested==['vocals'] else 'residual'
    wavfile.write(temp/(extra+'.wav'),rate,residual.astype(np.float32))
    manifest={**info,'source_rate':rate,'channels':original.shape[1],'samples':len(original),'files':requested+[extra],'backend':'CPUExecutionProvider','runtime_seconds':time.perf_counter()-started}
    store(temp/'result.json',manifest)
    try:os.rename(temp,target)
    except OSError:
        if not target.is_dir():raise
        shutil.rmtree(temp)
    completed(False)

if __name__=='__main__':
    args=argparse.ArgumentParser()
    args.add_argument('job',type=Path);args.add_argument('models',type=Path)
    opt=args.parse_args()
    try:main(opt.job.resolve(),opt.models.resolve())
    except Exception as exc:
        store(opt.job/'error.json',{'message':str(exc)});sys.exit(1)
