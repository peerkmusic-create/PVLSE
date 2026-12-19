import separate from '@audio/neural-separate';
import fs from 'node:fs'; import path from 'node:path'; import {execFileSync} from 'node:child_process';
for(const m of ['scnet','mel-roformer']){
  const x=new Float32Array(fs.readFileSync('input.raw').buffer);
  const a=[new Float32Array(x.length/2),new Float32Array(x.length/2)];
  for(let i=0;i<a[0].length;i++){a[0][i]=x[i*2];a[1][i]=x[i*2+1]}
  const session=async()=>({inputs:[{name:'mix_spec'}],outputs:[{name:'stems_spec'}],run:async({mix_spec})=>{
    fs.writeFileSync('spec.raw',Buffer.from(mix_spec.data.buffer,mix_spec.data.byteOffset,mix_spec.data.byteLength));
    execFileSync('python3',['graph.py',m]);
    const b=fs.readFileSync('out.raw');return {stems_spec:{data:new Float32Array(b.buffer,b.byteOffset,b.byteLength/4)}};
  }});
  const result=await separate(a,{sampleRate:44100,weights:path.resolve('weights'),model:m,targets:['vocals'],device:'cpu',session});
  const v=result.stems.vocals,raw=new Float32Array(a[0].length*2);
  for(let i=0;i<a[0].length;i++){raw[2*i]=v[0][i];raw[2*i+1]=v[1][i]}
  fs.writeFileSync(m+'.raw',Buffer.from(raw.buffer));
}
