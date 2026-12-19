"""Generate original electronic beds and compare both production workers on identical PCM."""
from pathlib import Path
import json,sys,subprocess,hashlib,time,resource,os
import numpy as np
from scipy import signal
from scipy.io import wavfile
audio,models,out=map(Path,sys.argv[1:4])
worker=Path(__file__).resolve().parents[2]/'Resources/Stems/worker.py'
out.mkdir(parents=True,exist_ok=True)
rate=44100;n=rate*8;t=np.arange(n)/rate;rng=np.random.default_rng(591)
beat=60/136
def pattern(dt,decay):
    return np.exp(-np.mod(t,dt)*decay)
kick=.49*pattern(beat,16)*np.sin(2*np.pi*(48*t+5*(1-np.exp(-np.mod(t,beat)*35))))
bass=.20*pattern(beat/2,8)*np.sin(2*np.pi*73.416*t)*(1-pattern(beat,22))
noise=signal.sosfilt(signal.butter(4,7200,fs=rate,btype='high',output='sos'),rng.normal(size=n))
hat=.22*noise*pattern(beat/4,62)
stab=.10*(signal.sawtooth(2*np.pi*219.5*t)+signal.sawtooth(2*np.pi*277.2*t))*pattern(beat,14)
bed=np.column_stack([kick+bass+hat+stab,kick+bass+np.roll(hat,35)+np.roll(stab,210)]).astype('f')
rows=[];cases=['straight','vibrato','breathy','spoken','no-vocal','instrumental-stems']
for case in cases:
    neg=case in ('no-vocal','instrumental-stems')
    if neg:v=np.zeros((n,2),'f')
    else:
        r,x=wavfile.read(audio/(case+'.wav'));assert r==rate
        if x.ndim==2:x=x.mean(axis=1)
        x=x.astype('d');x/=max(1e-8,np.max(abs(x)));on=int(np.flatnonzero(abs(x)>.015)[0])
        x=np.pad(x[on:on+n],(0,max(0,n-len(x[on:on+n]))))
        delayed=np.pad(x,(int(rate*beat*.75),0))[:n]
        g=.15 if case in ('breathy','spoken') else .42
        v=(g*np.column_stack([x+.12*delayed,x+.22*delayed])).astype('f')
    master=(bed+v).astype('f')
    for model in (['scnet'] if case=='instrumental-stems' else ['mel-roformer','scnet']):
        job=out/(case+'_'+model);job.mkdir(exist_ok=True)
        wavfile.write(job/'input.wav',rate,master)
        sources=['drums','bass','other','vocals'] if case=='instrumental-stems' else ['vocals']
        (job/'request.json').write_text(json.dumps(dict(schema=1,model=model,quality='reference',sources=sources)))
        start=time.perf_counter()
        subprocess.run([sys.executable,str(worker),str(job),str(models)],check=True)
        elapsed=time.perf_counter()-start;done=json.loads((job/'done.json').read_text());cache=out/'cache'/done['key']
        est=wavfile.read(cache/'vocals.wav')[1];assert est.shape==master.shape
        def db(sig,err):return float(10*np.log10((np.square(sig,dtype='d').sum()+1e-12)/(np.square(err,dtype='d').sum()+1e-12)))
        stems={k:wavfile.read(cache/(k+'.wav'))[1] for k in done['files']}
        null=float(np.max(abs(master.astype('d')-sum(s.astype('d') for s in stems.values()))))
        assert null<2e-6
        row=dict(case=case,model=model,seconds=round(elapsed,3),frames=n,sample_rate=rate,peak_reconstruction_error=null,cache=done['cached'],voice_sdr=None if neg else db(v,est-v),improvement=None if neg else db(v,est-v)-db(v,master-v),negative_vocal_db=db(est,master) if neg else None,sha256=hashlib.sha256(master.tobytes()).hexdigest())
        if case=='instrumental-stems':
            for k,ref in [('bass',np.column_stack([bass,bass])),('drums',np.column_stack([kick+hat,kick+np.roll(hat,35)])),('other',np.column_stack([stab,np.roll(stab,210)]))]:row[k+'_sdr']=db(ref,stems[k]-ref)
        rows.append(row);(out/'pilot.json').write_text(json.dumps(rows,indent=2));print(case,model,flush=True)
