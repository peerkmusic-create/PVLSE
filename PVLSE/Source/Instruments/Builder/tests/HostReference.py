from pedalboard import load_plugin
import numpy as np
from pathlib import Path
import csv,io,zipfile,warnings
from scipy.io import wavfile
import argparse
parser=argparse.ArgumentParser()
parser.add_argument('factory',type=Path);parser.add_argument('plugin',type=Path)
args=parser.parse_args()
z=zipfile.ZipFile(args.factory)
rows=list(csv.reader(io.StringIO(z.read('catalog.tsv').decode()),delimiter='\t'))
full=[r for r in rows if r[11]=='Hardgroove' and r[1]=='Full']
rng=np.random.RandomState(140)
r=full[int(rng.randint(0,2**32,dtype=np.uint32))%len(full)]
with warnings.catch_warnings():
 warnings.simplefilter('ignore');sr,x=wavfile.read(io.BytesIO(z.read(r[4])))
if x.dtype.kind=='u':x=(x.astype(float)-128)/128
if x.dtype.kind=='i':x=x.astype(float)/2**(x.dtype.itemsize*8-1)
if x.ndim==1:x=np.stack([x,x],axis=1)
v=load_plugin(str(args.plugin.resolve()))
start=.025
out=v([([144,41,127],start)],len(x)/sr+.2,sr,buffer_size=128)
pos=round(start*sr)+16
y=out[:,pos:pos+len(x)].T
rho=(x*y).sum()/np.sqrt((x*x).sum()*(y*y).sum())
assert rho>.97, (r[3],rho)
print('Host VST3 real / preset inicial /',r[11],r[3],'/ correlación a ganancia unitaria',rho)
