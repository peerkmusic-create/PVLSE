'use strict';
const q=s=>document.querySelector(s),dialog=q('dialog'),find=q('#search'),deck=q('.deck'),filters=q('#filters'),norm=s=>s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/[^a-z0-9]/g,'');
const lemonStart=devices.length;
devices.push(...[["Citrus", "Instrumentos", "Lemon Studio", "Sintetizador de modulación en frecuencia. Combina operadores y ajusta sus envolventes.", "Citrus.vst3"], ["Lemon Balance", "Efectos", "Lemon Studio", "Ajusta el volumen y el balance estéreo de la pista.", "Lemon Balance.vst3"], ["Lemon Chorus", "Efectos", "Lemon Studio", "Superpone copias moduladas para engrosar un sonido.", "Lemon Chorus.vst3"], ["Lemon Delay", "Efectos", "Lemon Studio", "Crea repeticiones sincronizadas al tempo y ajusta la señal que entra en el efecto.", "Lemon Delay.vst3"], ["Lemon Drop", "Efectos", "Lemon Studio", "Analiza la señal de audio recibida en el canal.", "Lemon Drop.vst3"], ["Lemon Drum Sampler", "Instrumentos", "Lemon Studio", "Distribuye muestras por pads y capas para crear un kit de batería.", "Lemon Drum Sampler.vst3"], ["Lemon Fast Distortion", "Efectos", "Lemon Studio", "Añade armónicos mediante distorsión.", "Lemon Fast Distortion.vst3"], ["Lemon Filter", "Efectos", "Lemon Studio", "Filtra la señal y ajusta el corte y la resonancia.", "Lemon Filter.vst3"], ["Lemon Flanger", "Efectos", "Lemon Studio", "Crea barridos con un retardo corto modulado.", "Lemon Flanger.vst3"], ["Lemon Formula Controller", "Efectos", "Lemon Studio", "Genera señales de control a partir de una expresión matemática.", "Lemon Formula Controller.vst3"], ["Lemon Limiter", "Efectos", "Lemon Studio", "Controla el nivel de los picos del canal.", "Lemon Limiter.vst3"], ["Lemon Parametric EQ", "Efectos", "Lemon Studio", "Ajusta frecuencias, ganancia y ancho de banda para equilibrar el espectro.", "Lemon Parametric EQ.vst3"], ["Lemon Peak Controller", "Efectos", "Lemon Studio", "Genera señales de control con la envolvente del audio y un LFO.", "Lemon Peak Controller.vst3"], ["Lemon Phaser", "Efectos", "Lemon Studio", "Modula la fase y crea barridos en el espectro.", "Lemon Phaser.vst3"], ["Lemon Reverb", "Efectos", "Lemon Studio", "Añade profundidad y ajusta la duración de la cola de reverberación.", "Lemon Reverb.vst3"], ["Lemon Sampler", "Instrumentos", "Lemon Studio", "Carga un archivo de audio y tócalo a distintas alturas desde un teclado MIDI.", "Lemon Sampler.vst3"], ["Lemon Slicer", "Instrumentos", "Lemon Studio", "Carga un loop y dispara sus cortes con notas MIDI.", "Lemon Slicer.vst3"], ["Lemon Soft Clipper", "Efectos", "Lemon Studio", "Redondea los picos de la señal mediante recorte suave.", "Lemon Soft Clipper.vst3"], ["Lemon SoundFont Player", "Instrumentos", "Lemon Studio", "Carga un banco SoundFont y elige un instrumento para tocarlo con MIDI.", "Lemon SoundFont Player.vst3"], ["Lemon Stereo Enhancer", "Efectos", "Lemon Studio", "Ajusta la amplitud de la imagen estéreo.", "Lemon Stereo Enhancer.vst3"], ["Lemon Stereo Shaper", "Efectos", "Lemon Studio", "Combina los canales izquierdo y derecho con una matriz de mezcla.", "Lemon Stereo Shaper.vst3"], ["Lemon Transient Processor", "Efectos", "Lemon Studio", "Modifica el ataque y el cuerpo de los sonidos percusivos.", "Lemon Transient Processor.vst3"], ["Lemon Trio", "Instrumentos", "Lemon Studio", "Sintetizador de tres osciladores. Combina formas de onda y ajusta la afinación de cada oscilador.", "Lemon Trio.vst3"], ["Lemon Vocoder", "Efectos", "Lemon Studio", "Combina el espectro de una señal moduladora con una portadora.", "Lemon Vocoder.vst3"], ["Press", "Efectos", "Lemon Studio", "Controla la dinámica del canal mediante compresión.", "Press.vst3"], ["Pulp Filter", "Efectos", "Lemon Studio", "Procesa la señal con filtros y modulación.", "Pulp Filter.vst3"], ["Smith", "Instrumentos", "Lemon Studio", "Sintetizador para crear timbres y tocar melodías desde el piano roll.", "Smith.vst3"], ["Tesla", "Efectos", "Lemon Studio", "Graba, edita y reproduce el audio de una pista desde el propio efecto.", "Tesla.vst3"]]);
const fromLemon=i=>i>=lemonStart;
const cats={all:'Todos',lemon:'Lemon Studio',todo:'VST3',peerk:'Peerk',synth:'Instrumentos',fx:'Efectos',native:'Nativos',midi:'MIDI'};
let chosen='all',visible=[],active=-1;
const gh='https://github.com/';
const makers=[
 ['Peerk','PVLSE DAW · Instrumentos, efectos y dispositivos MIDI',{'Instagram':'https://www.instagram.com/peerk_pvlse/','YouTube':'https://www.youtube.com/@peerkmusic','SoundCloud':'https://soundcloud.com/kreep360','Facebook':'https://www.facebook.com/Peerk-438330193002303/','Beatport':'https://www.beatport.com/artist/peerk/490034','PVLSE':'https://www.beatport.com/label/pvlse/162996','RIFT.':'https://www.beatport.com/label/rift/118255','GitHub':gh+'peerkmusic-create','PVLSE DAW':gh+'peerkmusic-create/PVLSE'}],

];

const openRB=gh+'pingw33n/OpenRB-338',mlStudio='https://michaellanemusic.de/ml-studio/',lemon=gh+'ItsAlphaNeon/Lemon-Studio';
const tech=[
 ['Lemon Studio','7 instrumentos y 21 efectos y herramientas VST3 de ItsAlphaNeon. Integración en PVLSE 1.6.',{'Lemon Studio · ItsAlphaNeon':lemon}],
 ['Nativos PVLSE','32 instrumentos y 2 efectos integrados por Peerk.',{'Créditos de los motores':'creditos.html'}],
 ['Peerk Circuit 338','Peerk desarrolló el panel, el kit de batería y la integración en PVLSE. El motor y el lector de canciones proceden de OpenRB-338.',{'OpenRB-338 · pingw33n y colaboradores':openRB}],
 ['F Loops / ML','Peerk adaptó Time Raster para ML Rhythm. El lector FLP procede de ML Studio, edición de Michael Lane. El proyecto de demostración adapta el de Lemon Studio, de ItsAlphaNeon.',{'Michael Lane':mlStudio,'ItsAlphaNeon':lemon}],
 ['Motor y formatos','Motor de audio, interfaz, integración de plugins y compresión de datos.',{'Tracktion Engine':gh+'Tracktion/tracktion_engine','JUCE':gh+'juce-framework/JUCE','Steinberg VST3':gh+'steinbergmedia/vst3sdk','Zstandard':gh+'facebook/zstd'}],
 ['Audio y MIDI','Procesado, escalas, acordes, ajuste temporal y exportación.',{'SoundCraft · storytold':gh+'storytold/soundcraft','Qtractor · Rui Nuno Capela':gh+'rncbc/qtractor','LMMS':gh+'LMMS/lmms','Rubber Band · Breakfast Quay':gh+'breakfastquay/rubberband','SoXR':'https://sourceforge.net/projects/soxr/','LAME':'https://lame.sourceforge.io/'}],
 ['Integraciones y referencias','OpenDaw sirvió de referencia para render, congelación y tomas. PEERK DOOM utiliza GZDoom como motor externo.',{'OpenDaw · Glen Rhodes':gh+'glenwrhodes/OpenDaw','GZDoom':gh+'ZDoom/gzdoom'}]
];
function links(parent,urls){
 const bar=document.createElement('div');bar.className='outlinks';
 for(const [text,href] of Object.entries(urls)){let a=document.createElement('a');a.textContent=text+' ↗';a.href=href;a.target='_blank';a.rel='noopener noreferrer';bar.append(a)}
 parent.append(bar)
}
const native14=i=>i>=26&&i<60;
function directory(){
 const list=q('#authors');
 for(const [j,[name,info,urls]] of [...makers,...tech].entries()){
 const row=document.createElement('section');row.className='credit';
 const h=document.createElement('h3'),p=document.createElement('p');h.textContent=name;p.textContent=info;row.append(h,p);links(row,urls);
 if(j===0){const a=document.createElement('a');a.href='#peerk';a.textContent='Ver dispositivos →';a.className='micro';a.onclick=()=>{find.value='';location.hash=a.hash;go();filters.scrollIntoView()};row.append(a)}list.append(row)
 }
}
function author(i){
 let [name,,urls]=makers[0],group=q('#author');group.replaceChildren();
 if(fromLemon(i)){name='ItsAlphaNeon';urls={'Lemon Studio':lemon}}
 let intro=document.createElement('strong');intro.textContent=name;group.append(intro);
 let refs={...urls};
 if(native14(i))refs={'Créditos del motor':'creditos.html#d'+i,...refs};
 if(i===0)refs={'Motor · OpenRB-338':openRB,...refs};
 if(i===2)refs={...refs,'Vídeo de cabecera · XS Project / Manne Bass':'https://www.youtube.com/watch?v=VLW1ieY4Izw'};
 if(i===127)refs={...refs,'ML Studio · Michael Lane':mlStudio,'Lemon Studio · ItsAlphaNeon':lemon};
 if(i===141)refs={'Motor · GZDoom':gh+'ZDoom/gzdoom',...refs};
 links(group,refs);
 q('#source').textContent=fromLemon(i)?'Lemon Studio · VST3 x64':({0:'Panel de Peerk · Motor y lectura de canciones de OpenRB-338',2:'Peerk · Demostración de Tripaloski Generator 1.2.0',4:'Panel reproducido a partir del código de Peerk',5:'Panel reproducido a partir del código de Peerk',91:'PVLSE 0.5.7 · Ecualizador en la vista de arreglo',121:'PVLSE 0.5.6 · Sampler en la vista de arreglo',127:'ML Rhythm · Adaptación de PVLSE Time Raster por Peerk'})[i]||(native14(i)?'PVLSE 1.6 · Nativos · Integración de Peerk':i>=60&&i!==122&&i!==123?'Panel renderizado desde el código de PVLSE':'Peerk · Interfaz');
}
const packs=new Map();
async function panel(img){
 let i=Number(img.dataset.index),k=Math.floor(i/8);
 try{
 if(!packs.has(k))packs.set(k,fetch('panels-'+k+'.json?v=14b').then(r=>{if(!r.ok)throw Error();return r.json()}));
 const data=await packs.get(k);img.src=data[i%8]
 }catch{packs.delete(k);img.alt='Volver a cargar · '+devices[i][0];img.onclick=e=>{e.preventDefault();e.stopPropagation();img.onclick=null;panel(img)}}
}
const lazy=new IntersectionObserver(rows=>{for(let r of rows)if(r.isIntersecting){lazy.unobserve(r.target);panel(r.target)}},{rootMargin:'380px'});
function shape(i,big=false){
 if(fromLemon(i)){
   const box=document.createElement('span');box.className='lemonUnit';
   const code=document.createElement('span');code.textContent='PVLSE 1.6  /  LEMON STUDIO';
   const line=document.createElement('strong');line.textContent=(devices[i][1]==='Instrumentos'?'INST':'FX')+'  '+String(i-lemonStart+1).padStart(2,'0');
   const type=document.createElement('span');type.textContent='VST3  /  x64';box.append(code,line,type);
   return box
 }
 const img=new Image();img.dataset.index=i;img.alt='Panel de '+devices[i][0];img.decoding='async';img.className='photo';
 if(big)panel(img);else lazy.observe(img);
 return img
}

directory();
function show(){
 const term=norm(find.value);lazy.disconnect();deck.replaceChildren();visible=[];
 for(const a of filters.children)a.classList.toggle('active',a.hash==='#'+chosen);
 [0,1,2,122,123,129,...devices.map((_,i)=>i).filter(i=>![0,1,2,122,123,129].includes(i))].forEach(i=>{const [name,group,maker,description,file]=devices[i];
 if((chosen==='lemon'?!fromLemon(i):chosen==='peerk'?!maker.includes('Peerk'):chosen==='native'?group!=='Nativos'&&!native14(i):chosen==='todo'?!file:chosen!=='all'&&(group!==cats[chosen]&&!(chosen==='synth'&&[121,122,123,124,125,128,129,130,131,133].includes(i))))||!norm([name,group,maker,description,file,native14(i)?'Nativos PVLSE':''].join(' ')).includes(term))return;
 visible.push(i);let a=document.createElement('a');a.className='unit';a.href='#d'+i;
 const head=document.createElement('div');head.className='between';const k=document.createElement('span');k.className='kind';k.textContent=native14(i)?'Nativos / '+group:group;const m=document.createElement('small');m.textContent=(fromLemon(i)?'Lemon Studio':makers[0][0])+' ↗';head.append(k,m);
 const b=document.createElement('b');b.textContent=name;a.append(head,shape(i),b);deck.append(a);
 a.onpointermove=e=>{if(e.pointerType!=='mouse'||matchMedia('(prefers-reduced-motion: reduce)').matches)return;const r=a.getBoundingClientRect();a.style.setProperty('--ry',((e.clientX-r.left)/r.width-.5)*12+'deg');a.style.setProperty('--rx',(.5-(e.clientY-r.top)/r.height)*12+'deg')}
 });
 q('#count').textContent=visible.length+' resultados';q('#scope').textContent=chosen==='todo'?'VST3 de fábrica de PVLSE para Windows x64.':chosen==='all'?'VST3 de fábrica y selección de dispositivos integrados.':cats[chosen]+' / PVLSE';
 if(!visible.length){let b=document.createElement('button');b.textContent='Ver todos los dispositivos →';b.onclick=()=>{find.value='';chosen='all';location.hash='all';show()};deck.append(b)}
}
function select(i){
 active=i;const [name,group,maker,text,file]=devices[i],id=group==='Instrumentos'?'p10':group==='MIDI'?'midi':name==='ML Rhythm'?'ml':/^(Shaper|Envelope Follower|LFO)$/.test(name)?'map':/^(Peerk|PEERK)/.test(name)?'p14':'fx';
 author(i);dialog.classList.remove('zoomed');q('.desk').setAttribute('aria-label','Ampliar '+name);q('#type').textContent=(native14(i)?'Nativos / ':'')+group+' / '+maker;q('dialog h2').textContent=name;q('.description').textContent=text;q('#module').textContent=fromLemon(i)?'Devices / Lemon / '+file:native14(i)?'PVLSE / Nativos / '+group:file?'Factory Devices / '+file:'Dispositivo integrado en PVLSE';
 q('#method').textContent=group==='Instrumentos'||[128,129,130,131,133].includes(i)||/^(Sampler|PEERK BASS|Peerk (Kick|Acid))/.test(name)?'Crea una pista MIDI y busca '+name+' en Instrumentos. Arrástralo a la pista y prueba una nota en el piano roll.':id==='midi'?'Inserta '+name+' desde Efectos MIDI antes del instrumento. Reproduce el clip para comprobar el resultado.':id==='ml'?'En F Loops, selecciona un canal y pulsa ML junto a TOOLS. Abre ML Rhythm y arrastra sobre los pasos.':'Busca '+name+' en Efectos de audio. Haz doble clic para insertarlo en la pista seleccionada. Pulsa VENTANA para abrir el editor.';
 if(fromLemon(i))q('#method').textContent='Abre F Loops → LEMON o busca Lemon Studio en el navegador de PVLSE. '+(group==='Instrumentos'?'Haz doble clic para crear un canal.':'Selecciona una pista antes de añadir el efecto.')+' Pulsa VENTANA para abrir el editor.';
 q('.desk').hidden=fromLemon(i);q('.desk').style.display=fromLemon(i)?'none':'';
 q('#guide').href='manual.html#'+(fromLemon(i)?'novedades':id);q('.desk').replaceChildren(shape(i,true));if(!dialog.open)dialog.showModal();dialog.scrollTop=0;
 for(const b of [q('#prev'),q('#next')])b.hidden=visible.length<2
}
function go(){
 const h=location.hash.slice(1);if(h==='autores'&&deck.children.length){if(dialog.open)dialog.close();q('#autores').scrollIntoView();return}
 if(/^d\d+$/.test(h)&&devices[+h.slice(1)]){let i=+h.slice(1);if(!visible.includes(i)){chosen='all';find.value='';show()}select(i);return}
 if(dialog.open)dialog.close();chosen=h==='swt'?'native':Object.hasOwn(cats,h)?h:'all';show();if(h==='autores')q('#autores').scrollIntoView()
}
function step(n){let i=visible[(visible.indexOf(active)+n+visible.length)%visible.length];if(i!==undefined){history.replaceState(null,'','#d'+i);select(i)}}
function closeUnit(){history.replaceState(null,'','#'+chosen);dialog.close()}
for(let [h,label] of Object.entries(cats)){let a=document.createElement('a');a.href='#'+h;a.textContent=label;a.onclick=()=>{find.value='';chosen=h;show()};filters.append(a)}
q('.close').onclick=closeUnit;dialog.oncancel=e=>{e.preventDefault();closeUnit()};dialog.onclick=e=>{if(e.target===dialog&&e.clientX<dialog.getBoundingClientRect().left)closeUnit()};
q('#next').onclick=()=>step(1);q('#prev').onclick=()=>step(-1);dialog.onkeydown=e=>{if(e.key==='ArrowRight')step(1);if(e.key==='ArrowLeft')step(-1)};
q('.desk').onclick=()=>{const z=dialog.classList.toggle('zoomed');q('.desk').setAttribute('aria-label',z?'Reducir imagen':'Ampliar imagen');dialog.scrollTop=0};
find.oninput=()=>{show()};window.onhashchange=go;go();
