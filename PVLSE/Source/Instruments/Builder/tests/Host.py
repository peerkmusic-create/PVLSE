from pedalboard import load_plugin
import numpy as np
from pathlib import Path
import argparse
parser = argparse.ArgumentParser()
parser.add_argument('plugin',type=Path)
p=load_plugin(str(parser.parse_args().plugin.resolve()))
assert p.is_instrument
print('Parameter count', len(p.parameters),flush=True)
for fs,b in [(44100,64),(48000,256),(96000,1024)]:
 y=p([([144,41,127],.02)],.5,fs,buffer_size=b)
 idx=np.flatnonzero(abs(y[0])>1e-5)
 print('MIDI',fs,b,y.shape,float(np.max(abs(y))),idx[:1],flush=True);assert y.shape==(2,round(.5*fs)) and np.isfinite(y).all() and len(idx)>0 and fs*.02<=idx[0]<fs*.02+120
print([k for k in p.parameters if 'rumble' in k],flush=True)
print('Host PASS',flush=True)
