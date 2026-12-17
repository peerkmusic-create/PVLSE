'use strict';
const q=s=>document.querySelector(s),dialog=q('dialog'),find=q('#search'),deck=q('.deck'),filters=q('#filters'),norm=s=>s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/[^a-z0-9]/g,'');
const cats={all:'Todos',todo:'VST3',peerk:'Peerk',synth:'Instrumentos',fx:'Efectos',native:'Nativos',midi:'MIDI'};
let chosen='all',visible=[],active=-1;
const gh='https://github.com/';
const makers=[
 ['Peerk','PVLSE DAW · Instrumentos, efectos y dispositivos MIDI',{'Instagram':'https://www.instagram.com/peerk_pvlse/','YouTube':'https://www.youtube.com/@peerkmusic','SoundCloud':'https://soundcloud.com/kreep360','Facebook':'https://www.facebook.com/Peerk-438330193002303/','Beatport':'https://www.beatport.com/artist/peerk/490034','PVLSE':'https://www.beatport.com/label/pvlse/162996','RIFT.':'https://www.beatport.com/label/rift/118255','GitHub':gh+'peerkmusic-create','PVLSE DAW':gh+'peerkmusic-create/PVLSE'}],

];

const openRB=gh+'pingw33n/OpenRB-338',mlStudio='https://michaellanemusic.de/ml-studio/',lemon=gh+'ItsAlphaNeon/Lemon-Studio';
const tech=[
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
 let intro=document.createElement('strong');intro.textContent=name;group.append(intro);
 let refs={...urls};
 if(native14(i))refs={'Créditos del motor':'creditos.html#d'+i,...refs};
 if(i===0)refs={'Motor · OpenRB-338':openRB,...refs};
 if(i===2)refs={...refs,'Vídeo de cabecera · XS Project / Manne Bass':'https://www.youtube.com/watch?v=VLW1ieY4Izw'};
 if(i===127)refs={...refs,'ML Studio · Michael Lane':mlStudio,'Lemon Studio · ItsAlphaNeon':lemon};
 if(i===141)refs={'Motor · GZDoom':gh+'ZDoom/gzdoom',...refs};
 links(group,refs);
 q('#source').textContent=({0:'Panel de Peerk · Motor y lectura de canciones de OpenRB-338',2:'Peerk · Demostración de Tripaloski Generator 1.2.0',4:'Panel reproducido a partir del código de Peerk',5:'Panel reproducido a partir del código de Peerk',91:'PVLSE 0.5.7 · Ecualizador en la vista de arreglo',121:'PVLSE 0.5.6 · Sampler en la vista de arreglo',127:'ML Rhythm · Adaptación de PVLSE Time Raster por Peerk'})[i]||(native14(i)?'PVLSE 1.4 · Nativos · Integración de Peerk':i>=60&&i!==122&&i!==123?'Panel renderizado desde el código de PVLSE':'Peerk · Interfaz');
}
// Display PEERK on the nameplates without scaling or moving the original controls.
const plates={
 26:[1117,601,145,22],31:[65,70,89,14],32:[57,565,198,29],33:[984,40,182,27],
 35:[903,537,277,40],36:[868,583,36,9],37:[1097,16,83,14],38:[75,583,57,12],
 39:[1071,212,77,13],41:[1080,577,80,14],42:[715,848,135,22],44:[1055,4,110,16],
 45:[1095,537,105,22],48:[1006,544,126,21],50:[385,190,92,15],
 52:[256,570,72,17],53:[1074,21,112,19],54:[83,35,125,28],58:[1130,27,70,16]
};
function panelSkin(i,src){
 if(!plates[i])return src;
 const [x,y,w,h]=plates[i],width=i===26?1280:1200,height=i===26?628:i===42?898:600;
 const xml='<svg xmlns="http://www.w3.org/2000/svg" width="'+width+'" height="'+height+'"><image width="100%" height="100%" href="'+src+'"/><rect x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" fill="#111214"/><g transform="translate('+(x+2)+' '+(y+1)+') scale('+((w-4)/900)+' '+((h-2)/107)+')">'+wordmark+'</g></svg>';
 return 'data:image/svg+xml;charset=utf-8,'+encodeURIComponent(xml);
}
const wordmark="<g transform=\"translate(52 5) skewX(-26)\" fill=\"#fff\" fill-rule=\"evenodd\">\n<path d=\"M0 0h32v97H0zM43 0h32v97H43zM86 0h32v97H86z\"/>\n<path d=\"M153 0h110l16 16v39l-15 15h-73v27h-38zM191 24v22h50V24z\"/>\n<path id=\"e\" d=\"M293 0h119v24h-81v12h69v23h-69v14h81v24H293z\"/>\n<path d=\"M426 0h119v24h-81v12h69v23h-69v14h81v24H426z\"/>\n<path d=\"M559 0h111l16 16v34l-16 15 24 32h-46l-20-29h-31v29h-38zM597 24v20h51V24z\"/>\n<path d=\"M704 0h38v35h15l38-35h49l-54 47 57 50h-53l-37-37h-15v37h-38z\"/>\n</g>";

const packs=new Map();
async function panel(img){
 let i=Number(img.dataset.index),k=Math.floor(i/8);
 try{
 if(!packs.has(k))packs.set(k,fetch('panels-'+k+'.json').then(r=>{if(!r.ok)throw Error();return r.json()}));
 const data=await packs.get(k);img.src=panelSkin(i,data[i%8])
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
 if((chosen==='peerk'?!maker.includes('Peerk'):chosen==='native'?group!=='Nativos'&&!native14(i):chosen==='todo'?!file:chosen!=='all'&&(group!==cats[chosen]&&!(chosen==='synth'&&[121,122,123,124,125,128,129,130,131,133].includes(i))))||!norm([name,group,maker,description,file,native14(i)?'Nativos PVLSE':''].join(' ')).includes(term))return;
 visible.push(i);let a=document.createElement('a');a.className='unit';a.href='#d'+i;
 const head=document.createElement('div');head.className='between';const k=document.createElement('span');k.className='kind';k.textContent=native14(i)?'Nativos / '+group:group;const m=document.createElement('small');m.textContent=makers[0][0]+' ↗';head.append(k,m);
 const b=document.createElement('b');b.textContent=name;a.append(head,shape(i),b);deck.append(a);
 a.onpointermove=e=>{if(e.pointerType!=='mouse'||matchMedia('(prefers-reduced-motion: reduce)').matches)return;const r=a.getBoundingClientRect();a.style.setProperty('--ry',((e.clientX-r.left)/r.width-.5)*12+'deg');a.style.setProperty('--rx',(.5-(e.clientY-r.top)/r.height)*12+'deg')}
 });
 q('#count').textContent=visible.length+' resultados';q('#scope').textContent=chosen==='todo'?'VST3 de fábrica de PVLSE para Windows x64.':chosen==='all'?'VST3 de fábrica y selección de dispositivos integrados.':cats[chosen]+' / PVLSE';
 if(!visible.length){let b=document.createElement('button');b.textContent='Ver todos los dispositivos →';b.onclick=()=>{find.value='';chosen='all';location.hash='all';show()};deck.append(b)}
}
function select(i){
 active=i;const [name,group,maker,text,file]=devices[i],id=group==='Instrumentos'?'p10':group==='MIDI'?'midi':name==='ML Rhythm'?'ml':/^(Shaper|Envelope Follower|LFO)$/.test(name)?'map':/^(Peerk|PEERK)/.test(name)?'p14':'fx';
 author(i);dialog.classList.remove('zoomed');q('.desk').setAttribute('aria-label','Ampliar '+name);q('#type').textContent=(native14(i)?'Nativos / ':'')+group+' / '+maker;q('dialog h2').textContent=name;q('.description').textContent=text;q('#module').textContent=native14(i)?'PVLSE / Nativos / '+group:file?'Factory Devices / '+file:'Dispositivo integrado en PVLSE';
 q('#method').textContent=group==='Instrumentos'||[128,129,130,131,133].includes(i)||/^(Sampler|PEERK BASS|Peerk (Kick|Acid))/.test(name)?'Crea una pista MIDI y busca '+name+' en Instrumentos. Arrástralo a la pista y prueba una nota en el piano roll.':id==='midi'?'Inserta '+name+' desde Efectos MIDI antes del instrumento. Reproduce el clip para comprobar el resultado.':id==='ml'?'En F Loops, selecciona un canal y pulsa ML junto a TOOLS. Abre ML Rhythm y arrastra sobre los pasos.':'Busca '+name+' en Efectos de audio. Haz doble clic para insertarlo en la pista seleccionada. Pulsa VENTANA para abrir el editor.';
 q('#guide').href='manual.html#'+id;q('.desk').replaceChildren(shape(i,true));if(!dialog.open)dialog.showModal();dialog.scrollTop=0;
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
