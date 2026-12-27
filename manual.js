'use strict';
const q=s=>document.querySelector(s),search=q('#query'),area=q('#article'),side=q('.bookside'),toc=q('#toc'),steps=q('#steps');
const normalize=s=>s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/\s*\+\s*/g,'+').replace(/\s+/g,' ').trim();
const make=(parent,tag,text,href)=>{const a=document.createElement(tag);a.textContent=text;if(href)a.href=href;parent.append(a);return a};
const intro={id:'novedades',g:'Inicio',t:'PVLSE 1.6.2',h:"<h2>Instalar PVLSE 1.6.2</h2><ol><li>Guarda el proyecto y cierra PVLSE.</li><li>Si ya tienes la 1.6 o la 1.6.1, ejecuta solo la <a href=\"./#descargas\">actualización 1.6.2</a>. Si empiezas desde cero o usas una versión anterior a la 1.6, instala primero PVLSE 1.6 y después aplica la actualización.</li><li>Abre PVLSE. El proyecto GOPNIK queda listo para reproducir. Si hay una sesión pendiente de recuperación, se recupera primero.</li></ol><h2>Efectos del máster</h2><p>En Arrangement, selecciona el efecto en la cadena de <strong>Main</strong> y pulsa <strong>EFECTOS</strong> en la cabecera del canal. Se abre el editor del efecto seleccionado, aunque el panel inferior esté cerrado. También puedes hacer doble clic en el módulo compacto.</p><p>Con <strong>Opciones → Ventanas de plugins según la pista activa</strong>, las ventanas del máster se ocultan al cambiar de pista y vuelven a aparecer al seleccionar Main. Pulsa <strong>FIJAR</strong> si quieres mantener una ventana a la vista.</p><h2>Proyecto GOPNIK</h2><p>El proyecto empieza a 150 BPM y contiene 13 pistas, 185 clips MIDI y 14 localizadores. En la primera parte suenan los pulsos de Peerk 90s Generator. En el compás 3 entran los dos primeros canales de Tripaloski. El tempo baja a 120 BPM y vuelve a 150 BPM.</p><p>Pulsa Ctrl + S para guardar tu propia copia. Para volver al original, elige <strong>Archivo → Abrir GOPNIK</strong>. Con <strong>Ctrl + N</strong> abres una sesión vacía.</p><h2>Marca el próximo inicio sin detener el tema</h2><p>Haz clic en el cuerpo de un clip, en una zona vacía de una pista o en la regla de tiempo. La barra verde marca el próximo inicio y la blanca sigue la reproducción. Pulsa Play para saltar a la marca. Con Espacio puedes parar y volver a arrancar desde ella. Con la rejilla activa, usa Alt + clic para marcar libremente.</p><p>Si marcas antes del bucle, oirás la entrada hasta que empiece a repetirse. Si marcas después, la reproducción continúa desde ese punto. Los límites del bucle se conservan. Puedes seleccionar el título de un clip o la barra del bucle sin mover la marca.</p><h2>VST3 y cadenas de efectos</h2><p>Arrastra un VST3 a una pista. El editor se abre en una ventana y el módulo compacto queda abajo. Al cerrar la ventana, el módulo conserva su tamaño. Haz doble clic en él para volver a abrirla.</p><p>Selecciona un efecto y pulsa Ctrl + D para duplicarlo. Arrastra la cabecera del módulo a otra pista para moverlo. Mantén Ctrl mientras lo arrastras para copiarlo con sus ajustes.</p><h2>Envíos A y B</h2><p>Sube A para enviar señal a Reverb y B para enviarla a Echo. Desde la cabecera de la pista puedes escuchar ambos retornos aunque el instrumento esté en Solo.</p><h2>Lemon Studio</h2><p>En el navegador selecciona Lemon Studio. En F Loops entra en Browser → LEMON. Encontrarás <a href=\"vst.html#lemon\">7 instrumentos y 21 efectos y herramientas</a>.</p><ol><li>Haz doble clic en Lemon Trio para crear un canal. Marca los pasos 1, 5, 9 y 13.</li><li>Selecciona ese canal y añade Lemon Delay. Para volver a abrir el editor, haz doble clic en el módulo.</li><li>Pulsa PAT y Play para escuchar el patrón. Guarda el proyecto con el efecto y sus ajustes.</li></ol><p>Lemon Sampler, Lemon Slicer y Lemon Drum Sampler necesitan audio. Carga un banco en Lemon SoundFont Player. Conserva los archivos externos al mover un proyecto.</p><p>La suite opcional de Modulawave se incluye en Extras. El catálogo de Lemon se instala dentro de PVLSE.</p>"};
const base=[chapters[0],intro,...chapters.slice(1)];
const index=new Map(),plain=document.createElement('div');
for(const c of base){plain.innerHTML=c.h;index.set(c.id,normalize(c.t+' '+c.g+' '+plain.textContent+' '+Array.from(plain.querySelectorAll('p,li,h2,b,span,td'),l=>l.textContent).join(' ')))}
const topics={ml:'ml rhythm|ml mix|referencia a/b|flp|mls|sidechain hacia|f loops ml',fl:'f loops|channel rack|patron',playlist:'playlist|f loops|mixer',arr:'arrangement|arreglo|consolidar|consolidacion',directo:'live|escena|lanzamiento',notes:'piano roll|legato|expresion mpe|fit to scale',map:'lfo|shaper|envelope follower|modulacion',fx:'sampler|efectos de audio|compresor|ecualizador',midi:'efectos midi|arpeggiator|midi effect',p4:'asio|interfaz de audio|buffer|latencia',p6:'biblioteca|importacion de muestras',p7:'bucle|transporte|rejilla',p8:'duplicar|dividir|cortar',p9:'warp|tonalidad',p10:'pista midi|clip midi',p11:'cuantiza|piano roll',p12:'grabacion|tomas',p13:'stems|sampler',p14:'vst3|plugin|instrumento',p15:'rack de|macros|variaciones',p16:'mezclador|retornos|envios',p17:'grupos|6 db total',p18:'automatiza',p19:'congelar|volcar|rendimiento',p20:'exporta|renderiza|wav|flac',p21:'guardado|recuperacion|copia de seguridad',p22:'correccion|se cierra|bloqueo',p23:'atajo|teclado',p27:'voz|microfono'};
let releases=[],all=base,current,warning='',lastData='',lastFetch=0;
const releaseLink='./#descargas',cacheKey='PVLSE.manual.notes.v1';
function expand(on){side.classList.toggle('expanded',on);q('#toggle').setAttribute('aria-expanded',on)}
q('#toggle').onclick=()=>expand(!side.classList.contains('expanded'));q('#print').onclick=()=>print();
function matches(s,terms){return terms.every(v=>s.includes(v))}
function nav(){
 toc.replaceChildren();let g='',n=0;
 const terms=normalize(search.value).split(' ').filter(Boolean);
 for(const c of all){
 if(!matches(index.get(c.id)||'',terms))continue;
 if(g!==c.g){g=c.g;make(toc,'h3',g)}
 const a=make(toc,'a',c.t,'#'+c.id);
 if(current===c)a.setAttribute('aria-current','page');
 n++
 }
 if(terms.length){
 let first=true;
 devices.forEach(([name,group,,text],i)=>{if(!matches(normalize(name+' '+group+' '+text),terms))return;
 if(first){make(toc,'h3','Dispositivos');first=false}
 make(toc,'a',name+' ↗','vst.html#d'+i);n++})
 }
 q('#hits').textContent=terms.length?n+' resultados':all.length+' capítulos y versiones';
 if(!n)make(toc,'p','Prueba con «bucle», «VST3» o «Ctrl+J».');
}
function highlight(){
 const term=search.value.trim();if(!term||term.length>90)return;
 const norm=s=>s.normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLowerCase(),needle=norm(term);
 if(!needle)return;
 const walk=document.createTreeWalker(area,NodeFilter.SHOW_TEXT),nodes=[];while(walk.nextNode())nodes.push(walk.currentNode);
 for(const node of nodes){let i=norm(node.data).indexOf(needle);if(i<0)continue;const match=node.splitText(i);match.splitText(Math.min(match.length,term.length));let m=document.createElement('mark');match.replaceWith(m);m.append(match)}
}
function noteBox(c,brief=false){
 const box=make(area,'section','');box.className='rel';
 if(brief){make(box,'a',c.t+' →','#'+c.id);if(c.body)make(box,'p',c.body.slice(0,200)+(c.body.length>200?'…':''));return}
 for(const s of c.body.split(/\n+/)){if(!s.trim())continue;make(box,/^#{1,6} /.test(s)?'h3':'p',s.replace(/^#{1,6} /,'').replace(/\*\*/g,'').replace(/^- /,'• '))}
 if(!c.body)make(box,'p','Esta publicación no incluye notas de uso.');
 make(box,'a','Ver descargas ↗',c.href)
}
function render(move=false){
 const id=location.hash.slice(1)||'inicio';current=all.find(c=>c.id===id)||base[0];
 area.replaceChildren();steps.replaceChildren();
 make(area,'span',current.g+(current.id.match(/^p\d/)?' / Ref. '+current.id.slice(1):'')).className='tag';
 make(area,'h1',current.t);document.title=current.t+' — Manual PVLSE';
 if(current.h)area.insertAdjacentHTML('beforeend',current.h);
 if(current===intro){
 if(warning)make(area,'p',warning);
 if(releases.length)releases.forEach(c=>noteBox(c,true));
 else{make(area,'a','F Loops ML →','#ml')}
 make(area,'p','');make(area,'a','Descargas ↗',releaseLink)
 }else if(current.href){
 noteBox(current);if(current.related.length)make(area,'h2','Cómo se usa');
 for(const c of current.related){const p=make(area,'p','');make(p,'a',c.t+' →','#'+c.id)}
 }else{
 const updates=releases.filter(r=>r.related.includes(current));
 if(updates.length){make(area,'h2','Cambios por versión');updates.forEach(c=>noteBox(c,true))}
 }
 const set=current.href?releases:base,k=set.indexOf(current);
 if(k>0)make(steps,'a','← '+set[k-1].t,'#'+set[k-1].id);
 if(k<set.length-1)make(steps,'a',set[k+1].t+' →','#'+set[k+1].id);
 highlight();nav();expand(false);
 let active=toc.querySelector('[aria-current]');if(active)toc.scrollTop=Math.max(0,active.offsetTop-170);
 if(move)window.scrollTo(0,Math.max(0,area.getBoundingClientRect().top+scrollY-(matchMedia('(max-width:760px)').matches?170:98)))
}
search.oninput=()=>{expand(true);nav();toc.scrollTop=0};search.onfocus=()=>expand(true);
search.onkeydown=e=>{if(e.key==='Enter')toc.querySelector('a')?.click();if(e.key==='Escape'){search.value='';nav();expand(false);search.blur()}};
toc.onclick=e=>{if(e.target.matches('a')){expand(false);search.blur();if(e.target.hash===location.hash)render(true)}};
window.onhashchange=()=>render(true);
function apply(data,msg=''){
 const val=JSON.stringify(data)+msg;if(lastData===val)return;lastData=val;warning=msg;
 releases=data.map(r=>{
 const ocultar=s=>/\b(?:relic|riverflux|voxengo|span|rf-\w)/i.test(s);if(ocultar(r.name))r.name=r.tag_name;if(ocultar(r.body))r.body='';const c={id:'release-'+r.id,t:r.name||r.tag_name,g:'Publicaciones',body:(r.body||'').trim(),href:releaseLink};
 if(!normalize(c.t).includes(normalize(r.tag_name.replace(/^v/,''))))c.t=r.tag_name+' / '+c.t;
 const text=normalize(c.t+' '+r.tag_name+' '+c.body);index.set(c.id,text);
 c.related=base.filter(b=>topics[b.id]&&new RegExp(topics[b.id]).test(text)||b.id==='ml'&&r.tag_name==='v1.5');
 return c});
 all=[...base,...releases];
 q('#edition').textContent='PVLSE / Windows x64'+(data.length?' / '+data[0].tag_name:'');
 if(current?.href||location.hash.startsWith('#release-')||current===intro||!current||topics[current.id]){const was=side.classList.contains('expanded');render(false);if(was)expand(true)}else nav()
}
apply([{id:162,tag_name:'v1.6.2',name:'PVLSE 1.6.2 · Efectos del máster',body:'Los editores nativos y VST3 del máster se abren con el seguimiento de pista activo. En Main, EFECTOS abre el efecto seleccionado. También puedes hacer doble clic en el módulo compacto.'},{id:161,tag_name:'v1.6.1',name:'PVLSE 1.6.1 · GOPNIK y edición durante la reproducción',body:'Nuevo proyecto de inicio, arranque de Play optimizado con Kick y Acid, cursor independiente, editor VST3 flotante, duplicación de efectos y previsualización al arrastrar muestras. Mejoras en Delay, Echo, Reverb y en los retornos con Solo.'},{id:160,tag_name:'v1.6',name:'PVLSE 1.6 · Cambios del motor',body:'F Loops incorpora ritmos euclídeos, ciclos por canal, swing, repeticiones y nuevas herramientas de piano roll.\nEl mezclador se ajusta al abrir un editor de dispositivos.\nLa grabación MIDI conserva los cambios de control y distingue las notas de cada canal. Se han corregido cortes de preescucha al repetir una nota.\nLa salida de los VST filtra muestras inválidas. El autoguardado protege la última copia y la exportación comprueba si dos archivos comparten destino.'}]);
render(!!location.hash);
