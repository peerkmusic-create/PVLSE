"""Signal, cache/refinement and recovery checks against the production CPU worker."""
from pathlib import Path
import tempfile,sys,json,subprocess,hashlib,time
import numpy as np
from scipy.io import wavfile
worker=Path(__file__).resolve().parents[2]/'Resources/Stems/worker.py'
models=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve();out.mkdir(parents=True,exist_ok=True)
def run(name,req,wav=None,rate=48000,fail=False,weights=models):
    d=out/name;d.mkdir(exist_ok=True)
    (d/'request.json').write_text(json.dumps(req))
    if wav is not None:wavfile.write(d/'input.wav',rate,np.asarray(wav,'f'))
    test=subprocess.run([sys.executable,str(worker),str(d),str(weights)],timeout=240)
    assert bool(test.returncode)==fail,name
    return json.loads((d/('error.json' if fail else 'done.json')).read_text())
def req():return {'schema':1,'model':'scnet','sources':['vocals'],'quality':'reference'}
n=48000*2+37;x=np.zeros((n,2),'f');x[[0,7003,8005,n-1],0]=[2.4,-.4,.7,-.5];x[:,1]=-x[:,0]
non=run('impulsos-ñ',req(),x)
def stems(result):return [wavfile.read(out/'cache'/result['key']/(f+'.wav'))[1] for f in result['files']]
v,i=stems(non);assert len(v)==n and v.shape==x.shape and np.max(np.abs(v.astype('d')+i-x))<2e-6
assert np.max(i)>1.0 or np.max(abs(v))>1.0
assert run('repetir',req(),x)['cached']
mono=np.sin(2*np.pi*440*np.arange(321)/32000).astype('f')*.2
small=run('mono-breve',req(),mono,32000);assert stems(small)[0].shape==mono.shape
bad=out/'audio-dañado';bad.mkdir(exist_ok=True);(bad/'input.wav').write_bytes(b'broken');run(bad.name,req(),fail=True)
run('modelo-ausente',req(),mono,32000,True,weights=out/'missing')
edit={'schema':1,'op':'transfer','parent':non['key'],'target':'vocals','sink':'instrumental','a':.03,'b':1.4,'low':300.,'high':6000.}
cor=run('edición',edit);cv,ci=stems(cor);assert (cv[:1440]==v[:1440]).all() and (cv[67200:]==v[67200:]).all()
assert np.max(abs(cv.astype('d')+ci-x))<2e-6
assert np.max(abs(cv-v))>0
ed2={**edit,'op':'patch','donor':non['key'],'parent':cor['key']}
patch=run('restaurar-fragmento',ed2);pv,pi=stems(patch);assert np.max(abs(pv.astype('d')+pi-x))<2e-6
run('candidato-ajeno',{**ed2,'donor':small['key']},fail=True)
report={'resample_hz':[48000,32000],'stereo_frames':n,'mono_frames':len(mono),'peak_null_stereo':float(np.max(abs(v.astype('d')+i-x))),'peak_null_transfer':float(np.max(abs(cv.astype('d')+ci-x))),'peak_null_patch':float(np.max(abs(pv.astype('d')+pi-x))),'cache':True,'unicode':True,'invalid_audio_rejected':True,'missing_model_rejected':True,'incompatible_candidate_rejected':True,'above_full_scale_preserved':True}
(out/'contracts.json').write_text(json.dumps(report,indent=2));print(json.dumps(report))
