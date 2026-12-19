import urllib.request as u,zipfile,io,os,json
from pathlib import Path
import sys
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
url='https://zenodo.org/api/records/1193957/files/VocalSet.zip/content'
class Remote(io.RawIOBase):
 def __init__(self):self.pos=0;self.size=2077087366
 def seekable(self):return True
 def tell(self):return self.pos
 def seek(self,o,w=0):
  self.pos=[o,self.pos+o,self.size+o][w];return self.pos
 def read(self,n=-1):
  if n<0:n=self.size-self.pos
  n=min(self.size-self.pos,n)
  if n<=0:return b''
  start=self.pos;req=u.Request(url+'?start='+str(start)+'&n='+str(n),headers={'Range':f'bytes={start}-{start+n-1}'})
  with u.urlopen(req,timeout=35) as r:
   if r.status!=206: raise OSError('Range '+str(r.status))
   b=r.read(n)
  self.pos+=len(b);return b
with zipfile.ZipFile(Remote()) as z:
 names=[n for n in z.namelist() if n.startswith('VocalSet1-2/') and n.endswith('.wav') and not '/._' in n] or [n for n in z.namelist() if n.endswith('.wav') and not n.startswith('__MACOSX')]
 print(len(names),names[:12],flush=True)
 chosen=[]
 for mode,performer in [('straight','female1/'),('vibrato','male4/'),('breathy','female3/'),('spoken','male2/')]:
  a=next((k for k in names if performer in k and '/'+mode+'/' in k),None)
  if a:
   path=out/(mode+'.wav');path.write_bytes(z.read(a));chosen.append((mode,a))
 (out/'vocalset.json').write_text(json.dumps(chosen))
