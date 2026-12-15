'use strict';
const q=s=>document.querySelector(s),dialog=q('dialog'),find=q('#search'),deck=q('.deck'),filters=q('#filters'),norm=s=>s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/[^a-z0-9]/g,'');
const cats={todo:'VST3',synth:'Instrumentos',fx:'Efectos',relic:'RELIC Suite',native:'Nativos',midi:'MIDI',all:'Todos'};
let chosen='todo',visible=[],active=-1;
function shape(seed,big=false){
 const svg=document.createElementNS('http://www.w3.org/2000/svg','svg');
 svg.setAttribute('viewBox','0 0 360 96');svg.setAttribute('preserveAspectRatio','none');svg.setAttribute('class','shape');svg.setAttribute('aria-hidden','true');
 if(big)svg.style.cssText='width:100%;height:100%';
 for(let j=0;j<(big?25:10);j++){
 let points=[],z=j/(big?25:10);for(let n=0;n<=120;n++){
 let x=n/120,t=x*6.283,y=Math.sin(t*(seed%5+1)+z*3)*Math.cos(t*((seed%13)*.25+1)+z*4.5+seed)*Math.pow(Math.sin(x*Math.PI),.6);
 points.push((x*322+z*36).toFixed(2)+','+(62-32*z+29*y).toFixed(2))
 }
 const p=document.createElementNS(svg.namespaceURI,'polyline');p.setAttribute('points',points.join(' '));p.setAttribute('fill','none');p.setAttribute('stroke',j===0?'#ecebe7':'#ff4834');p.setAttribute('stroke-width',big?'.8':'1.4');p.setAttribute('opacity',1-z*.67);svg.append(p)
 }return svg
}
function show(){
 const term=norm(find.value);deck.replaceChildren();visible=[];
 for(const a of filters.children)a.classList.toggle('active',a.hash==='#'+chosen);
 devices.forEach(([name,group,maker,description,file],i)=>{
 if((chosen==='todo'?!file:chosen!=='all'&&group!==cats[chosen])||!norm([name,group,maker,description,file].join(' ')).includes(term))return;
 visible.push(i);let a=document.createElement('a');a.className='unit';a.href='#d'+i;
 const head=document.createElement('div');head.className='between';const k=document.createElement('span');k.className='kind';k.textContent=group;const m=document.createElement('small');m.textContent=maker+' ↗';head.append(k,m);
 const b=document.createElement('b');b.textContent=name;a.append(head,b,shape(i));deck.append(a);
 a.onpointermove=e=>{if(e.pointerType!=='mouse'||matchMedia('(prefers-reduced-motion: reduce)').matches)return;const r=a.getBoundingClientRect();a.style.setProperty('--ry',((e.clientX-r.left)/r.width-.5)*12+'deg');a.style.setProperty('--rx',(.5-(e.clientY-r.top)/r.height)*12+'deg')}
 });
 q('#count').textContent=visible.length+' resultados';q('#scope').textContent=chosen==='todo'?'VST3 incluidos en PVLSE 1.0 para Windows x64.':chosen==='all'?'VST3 de fábrica y selección de dispositivos integrados.':cats[chosen]+' / PVLSE';
 if(!visible.length){let b=document.createElement('button');b.textContent='Ver todos los dispositivos →';b.onclick=()=>{find.value='';chosen='all';location.hash='all';show()};deck.append(b)}
}
function select(i){
 active=i;const [name,group,maker,text,file]=devices[i],id=group==='Instrumentos'?'p10':group==='RELIC Suite'?'relic':group==='MIDI'?'midi':name==='ML Rhythm'?'ml':/^(Shaper|Envelope Follower|LFO)$/.test(name)?'map':/^(Peerk|PEERK)/.test(name)?'p14':'fx';
 q('#type').textContent=group+' / '+maker;q('dialog h2').textContent=name;q('.description').textContent=text;q('#module').textContent=file?'Factory Devices / '+(id==='relic'?'RELIC Suite / ':'')+file:'Dispositivo integrado en PVLSE';
 q('#method').textContent=group==='Instrumentos'||/^(Sampler|PEERK BASS|Peerk (Kick|Acid))/.test(name)?'Crea una pista MIDI y busca '+name+' en Instrumentos. Arrástralo a la pista y prueba una nota en el piano roll.':id==='midi'?'Inserta '+name+' desde Efectos MIDI antes del instrumento. Reproduce el clip para comprobar el resultado.':id==='ml'?'En F Loops, selecciona un canal y pulsa ML junto a TOOLS. Abre ML Rhythm y arrastra sobre los pasos.':id==='relic'?'Abre Efectos de audio → RELIC Suite. Arrastra '+name+' a la pista o al máster. Pulsa VENTANA para recuperar el editor.':'Busca '+name+' en Efectos de audio. Haz doble clic para insertarlo en la pista seleccionada. Pulsa VENTANA para abrir el editor.';
 q('#guide').href='manual.html#'+id;q('.desk').replaceChildren(shape(i,true));if(!dialog.open)dialog.showModal();dialog.scrollTop=0;
 for(const b of [q('#prev'),q('#next')])b.hidden=visible.length<2
}
function go(){
 const h=location.hash.slice(1);
 if(/^d\d+$/.test(h)&&devices[+h.slice(1)]){let i=+h.slice(1);if(!visible.includes(i)){chosen=devices[i][4]?'todo':'all';find.value='';show()}select(i);return}
 if(dialog.open)dialog.close();chosen=Object.hasOwn(cats,h)?h:'todo';show()
}
function step(n){let i=visible[(visible.indexOf(active)+n+visible.length)%visible.length];if(i!==undefined){history.replaceState(null,'','#d'+i);select(i)}}
function closeUnit(){history.replaceState(null,'','#'+chosen);dialog.close()}
for(let [h,label] of Object.entries(cats)){let a=document.createElement('a');a.href='#'+h;a.textContent=label;a.onclick=()=>{find.value='';chosen=h;show()};filters.append(a)}
q('.close').onclick=closeUnit;dialog.oncancel=e=>{e.preventDefault();closeUnit()};dialog.onclick=e=>{if(e.target===dialog&&e.clientX<dialog.getBoundingClientRect().left)closeUnit()};
q('#next').onclick=()=>step(1);q('#prev').onclick=()=>step(-1);dialog.onkeydown=e=>{if(e.key==='ArrowRight')step(1);if(e.key==='ArrowLeft')step(-1)};
find.oninput=()=>{if(find.value&&chosen==='todo')chosen='all';show()};window.onhashchange=go;go();
