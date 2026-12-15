'use strict';
const q=s=>document.querySelector(s),dialog=q('dialog'),find=q('#search'),deck=q('.deck'),filters=q('#filters'),norm=s=>s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/[^a-z0-9]/g,'');
const cats={all:'Todos',todo:'VST3',peerk:'Peerk',swt:'swtdr34mz',synth:'Instrumentos',fx:'Efectos',relic:'RELIC Suite',native:'Nativos',midi:'MIDI'};
let chosen='all',visible=[],active=-1;
const gh='https://github.com/', sw='https://swtdr34mz-afk.github.io/',rf='https://riverfluxaudio.com/relic';
const makers=[
 ['Peerk','PVLSE DAW · Instrumentos, efectos y dispositivos MIDI',{'Instagram':'https://www.instagram.com/peerk_pvlse/','YouTube':'https://www.youtube.com/@peerkmusic','SoundCloud':'https://soundcloud.com/kreep360','Facebook':'https://www.facebook.com/Peerk-438330193002303/','Beatport':'https://www.beatport.com/artist/peerk/490034','PVLSE':'https://www.beatport.com/label/pvlse/162996','RIFT.':'https://www.beatport.com/label/rift/118255','GitHub':gh+'peerkmusic-create','PVLSE DAW':gh+'peerkmusic-create/PVLSE'}],
 ['RiverFlux Audio','RELIC Suite · 20 procesadores incluidos en PVLSE',{'RELIC Suite':rf,'RiverFlux Audio':'https://riverfluxaudio.com/','YouTube':'https://www.youtube.com/@RiverFluxAudio','Instagram':'https://www.instagram.com/riverfluxaudio/','Gumroad':'https://riverfluxaudio.gumroad.com/','Soporte':'https://riverfluxaudio.com/support'}],
 ['swtdr34mz','32 instrumentos y 2 efectos incluidos en PVLSE',{'Catálogo':sw,'GitHub':gh+'swtdr34mz-afk','YouTube':'https://youtube.com/@errorkit','Ko-fi':'https://ko-fi.com/swtdr34mz','Discord':'https://discord.gg/QEp8KqBcdG'}]
];
const repos='CRUISE COLLAPSE-VST DAMPF DR34MLESS DRUMFRUIT HYDRATE F1VE FIKH-ST MF-FRANZB-R HARTERMIST HD-0815 ULIS-DMNA HEXENKESSEL JD-NEIN KIRRE Konsequent-37 Matratze PILSNER-23 PIPAPO PROBLEM-12 PROBLEM-6-VST REEVES GALA_SH-1T SCHALL-RAUM SCHULTZ SOLARIUM-23A SUEDPOL-1A SUPER-GEMEIN SUPERLOVA T000R TIMEZONE TREEGONE UNFASSBAR-M YR-1998'.split(' ');
const openRB=gh+'pingw33n/OpenRB-338',mlStudio='https://michaellanemusic.de/ml-studio/',lemon=gh+'ItsAlphaNeon/Lemon-Studio';
const tech=[
 ['Peerk Circuit 338','Peerk desarrolló el panel, el kit de batería y la integración en PVLSE. El motor y el lector de canciones proceden de OpenRB-338.',{'OpenRB-338 · pingw33n y colaboradores':openRB}],
 ['F Loops / ML','Peerk adaptó Time Raster para ML Rhythm. El lector FLP procede de ML Studio, edición de Michael Lane. El proyecto de demostración adapta el de Lemon Studio, de ItsAlphaNeon.',{'Michael Lane':mlStudio,'ItsAlphaNeon':lemon}],
 ['Motor y formatos','Motor de audio, interfaz, integración de plugins y compresión de datos.',{'Tracktion Engine':gh+'Tracktion/tracktion_engine','JUCE':gh+'juce-framework/JUCE','Steinberg VST3':gh+'steinbergmedia/vst3sdk','Zstandard':gh+'facebook/zstd'}],
 ['Audio y MIDI','Procesado, escalas, acordes, ajuste temporal y exportación.',{'SoundCraft · storytold':gh+'storytold/soundcraft','Qtractor · Rui Nuno Capela':gh+'rncbc/qtractor','LMMS':gh+'LMMS/lmms','Rubber Band · Breakfast Quay':gh+'breakfastquay/rubberband','SoXR':'https://sourceforge.net/projects/soxr/','LAME':'https://lame.sourceforge.io/'}],
 ['Integraciones y referencias','OpenDaw sirvió de referencia para render, congelación y tomas. SPAN, de Aleksey Vaneev, se instala por separado. PEERK DOOM utiliza GZDoom como motor externo.',{'OpenDaw · Glen Rhodes':gh+'glenwrhodes/OpenDaw','Voxengo SPAN':'https://www.voxengo.com/product/span/','GZDoom':gh+'ZDoom/gzdoom'}]
];
function links(parent,urls){
 const bar=document.createElement('div');bar.className='outlinks';
 for(const [text,href] of Object.entries(urls)){let a=document.createElement('a');a.textContent=text+' ↗';a.href=href;a.target='_blank';a.rel='noopener noreferrer';bar.append(a)}
 parent.append(bar)
}
const makerId=i=>i<6||i>=60?0:i<26?1:2;
function directory(){
 const list=q('#authors');
 for(const [j,[name,info,urls]] of [...makers,...tech].entries()){
 const row=document.createElement('section');row.className='credit';
 const h=document.createElement('h3'),p=document.createElement('p');h.textContent=name;p.textContent=info;row.append(h,p);links(row,urls);
 if(j<3){const a=document.createElement('a');a.href='#'+['peerk','relic','swt'][j];a.textContent='Ver dispositivos →';a.className='micro';a.onclick=()=>{find.value='';location.hash=a.hash;go();filters.scrollIntoView()};row.append(a)}list.append(row)
 }
}
function author(i){
 let [name,,urls]=makers[makerId(i)],group=q('#author');group.replaceChildren();
 let intro=document.createElement('strong');intro.textContent=name;group.append(intro);
 let refs={...urls};
 if(makerId(i)===2)refs={[i===26?'ARIA / CRUISE':'Proyecto original']:gh+'swtdr34mz-afk/'+repos[i-26],...urls};
 if(i===0)refs={'Motor · OpenRB-338':openRB,...refs};
 if(i===2)refs={...refs,'Vídeo de cabecera · XS Project / Manne Bass':'https://www.youtube.com/watch?v=VLW1ieY4Izw'};
 if(i===127)refs={...refs,'ML Studio · Michael Lane':mlStudio,'Lemon Studio · ItsAlphaNeon':lemon};
 if(i===141)refs={'Motor · GZDoom':gh+'ZDoom/gzdoom',...refs};
 links(group,refs);
 q('#source').textContent=({0:'Panel de Peerk · Motor y lectura de canciones de OpenRB-338',2:'Peerk · Demostración de Tripaloski Generator 1.2.0',4:'Panel reproducido a partir del código de Peerk',5:'Panel reproducido a partir del código de Peerk',26:'ARIA · Versión MPC de swtdr34mz · Actualmente CRUISE',91:'PVLSE 0.5.7 · Ecualizador en la vista de arreglo',121:'PVLSE 0.5.6 · Sampler en la vista de arreglo',127:'ML Rhythm · Adaptación de PVLSE Time Raster por Peerk'})[i]||(makerId(i)?'Imagen de '+name+' · La versión puede variar':i>=60&&i!==122&&i!==123?'Panel renderizado desde el código de PVLSE':'Peerk · Interfaz');
}
const packs=new Map();
async function panel(img){
 let i=Number(img.dataset.index),k=Math.floor(i/8);
 try{
 if(!packs.has(k))packs.set(k,fetch('panels-'+k+'.json').then(r=>{if(!r.ok)throw Error();return r.json()}));
 const data=await packs.get(k);img.src=data[i%8]
 }catch{packs.delete(k);img.alt='Volver a cargar · '+devices[i][0];img.onclick=e=>{e.preventDefault();e.stopPropagation();img.onclick=null;panel(img)}}
}
const lazy=new IntersectionObserver(rows=>{for(let r of rows)if(r.isIntersecting){lazy.unobserve(r.target);panel(r.target)}},{rootMargin:'380px'});
function shape(i,big=false){
 const img=new Image();img.dataset.index=i;img.alt='Panel de '+devices[i][0];img.decoding='async';img.className='photo';
 if(big)panel(img);else lazy.observe(img);
 return img
}

directory();
function show(){
 const term=norm(find.value);lazy.disconnect();deck.replaceChildren();visible=[];
 for(const a of filters.children)a.classList.toggle('active',a.hash==='#'+chosen);
 [0,1,2,122,123,129,...devices.map((_,i)=>i).filter(i=>![0,1,2,122,123,129].includes(i))].forEach(i=>{const [name,group,maker,description,file]=devices[i];
 if((chosen==='peerk'?makerId(i)!==0:chosen==='swt'?makerId(i)!==2:chosen==='todo'?!file:chosen!=='all'&&(group!==cats[chosen]&&!(chosen==='synth'&&[121,122,123,124,125,128,129,130,131,133].includes(i))))||!norm([name,group,maker,description,file].join(' ')).includes(term))return;
 visible.push(i);let a=document.createElement('a');a.className='unit';a.href='#d'+i;
 const head=document.createElement('div');head.className='between';const k=document.createElement('span');k.className='kind';k.textContent=group;const m=document.createElement('small');m.textContent=makers[makerId(i)][0]+' ↗';head.append(k,m);
 const b=document.createElement('b');b.textContent=name;a.append(head,shape(i),b);deck.append(a);
 a.onpointermove=e=>{if(e.pointerType!=='mouse'||matchMedia('(prefers-reduced-motion: reduce)').matches)return;const r=a.getBoundingClientRect();a.style.setProperty('--ry',((e.clientX-r.left)/r.width-.5)*12+'deg');a.style.setProperty('--rx',(.5-(e.clientY-r.top)/r.height)*12+'deg')}
 });
 q('#count').textContent=visible.length+' resultados';q('#scope').textContent=chosen==='todo'?'VST3 incluidos en PVLSE 1.0 para Windows x64.':chosen==='all'?'VST3 de fábrica y selección de dispositivos integrados.':cats[chosen]+' / PVLSE';
 if(!visible.length){let b=document.createElement('button');b.textContent='Ver todos los dispositivos →';b.onclick=()=>{find.value='';chosen='all';location.hash='all';show()};deck.append(b)}
}
function select(i){
 active=i;const [name,group,maker,text,file]=devices[i],id=group==='Instrumentos'?'p10':group==='RELIC Suite'?'relic':group==='MIDI'?'midi':name==='ML Rhythm'?'ml':/^(Shaper|Envelope Follower|LFO)$/.test(name)?'map':/^(Peerk|PEERK)/.test(name)?'p14':'fx';
 author(i);dialog.classList.remove('zoomed');q('.desk').setAttribute('aria-label','Ampliar '+name);q('#type').textContent=group+' / '+maker;q('dialog h2').textContent=name;q('.description').textContent=text;q('#module').textContent=file?'Factory Devices / '+(id==='relic'?'RELIC Suite / ':'')+file:'Dispositivo integrado en PVLSE';
 q('#method').textContent=group==='Instrumentos'||[128,129,130,131,133].includes(i)||/^(Sampler|PEERK BASS|Peerk (Kick|Acid))/.test(name)?'Crea una pista MIDI y busca '+name+' en Instrumentos. Arrástralo a la pista y prueba una nota en el piano roll.':id==='midi'?'Inserta '+name+' desde Efectos MIDI antes del instrumento. Reproduce el clip para comprobar el resultado.':id==='ml'?'En F Loops, selecciona un canal y pulsa ML junto a TOOLS. Abre ML Rhythm y arrastra sobre los pasos.':id==='relic'?'Abre Efectos de audio → RELIC Suite. Arrastra '+name+' a la pista o al máster. Pulsa VENTANA para recuperar el editor.':'Busca '+name+' en Efectos de audio. Haz doble clic para insertarlo en la pista seleccionada. Pulsa VENTANA para abrir el editor.';
 q('#guide').href='manual.html#'+id;q('.desk').replaceChildren(shape(i,true));if(!dialog.open)dialog.showModal();dialog.scrollTop=0;
 for(const b of [q('#prev'),q('#next')])b.hidden=visible.length<2
}
function go(){
 const h=location.hash.slice(1);if(h==='autores'&&deck.children.length){if(dialog.open)dialog.close();q('#autores').scrollIntoView();return}
 if(/^d\d+$/.test(h)&&devices[+h.slice(1)]){let i=+h.slice(1);if(!visible.includes(i)){chosen='all';find.value='';show()}select(i);return}
 if(dialog.open)dialog.close();chosen=Object.hasOwn(cats,h)?h:'all';show();if(h==='autores')q('#autores').scrollIntoView()
}
function step(n){let i=visible[(visible.indexOf(active)+n+visible.length)%visible.length];if(i!==undefined){history.replaceState(null,'','#d'+i);select(i)}}
function closeUnit(){history.replaceState(null,'','#'+chosen);dialog.close()}
for(let [h,label] of Object.entries(cats)){let a=document.createElement('a');a.href='#'+h;a.textContent=label;a.onclick=()=>{find.value='';chosen=h;show()};filters.append(a)}
q('.close').onclick=closeUnit;dialog.oncancel=e=>{e.preventDefault();closeUnit()};dialog.onclick=e=>{if(e.target===dialog&&e.clientX<dialog.getBoundingClientRect().left)closeUnit()};
q('#next').onclick=()=>step(1);q('#prev').onclick=()=>step(-1);dialog.onkeydown=e=>{if(e.key==='ArrowRight')step(1);if(e.key==='ArrowLeft')step(-1)};
q('.desk').onclick=()=>{const z=dialog.classList.toggle('zoomed');q('.desk').setAttribute('aria-label',z?'Reducir imagen':'Ampliar imagen');dialog.scrollTop=0};
find.oninput=()=>{show()};window.onhashchange=go;go();
