'use strict';
const q=s=>document.querySelector(s),search=q('#query'),area=q('#article'),side=q('.bookside'),toc=q('#toc'),steps=q('#steps');
const normalize=s=>s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/\s*\+\s*/g,'+').replace(/\s+/g,' ').trim();
const make=(parent,tag,text,href)=>{const a=document.createElement(tag);a.textContent=text;if(href)a.href=href;parent.append(a);return a};
const intro={id:'novedades',g:'Inicio',t:'PVLSE 1.5.2 · Reparación de seguridad',h:'<p>Se ha retirado la actualización 1.5.1. No la ejecutes, tampoco para desinstalarla.</p><ol><li>Guarda el proyecto y cierra PVLSE. Extrae el ZIP completo en una carpeta nueva. Abre PVLSE_1.5.2.exe.</li><li>Comprueba la ruta del DAW. Si solo descargaste el archivo, puedes elegir «Solo analizar».</li><li>Si ejecutaste la 1.5.1, marca «Examen completo». Revisa las copias identificadas y confirma. Windows puede pedir permiso varias veces para Microsoft Defender.</li><li>Revisa el historial de protección. Si hay detecciones sin resolver, no abras el DAW.</li></ol><p>La herramienta requiere Defender activo y actualizado. No desactives la protección. Solo elimina las copias del antiguo actualizador que coinciden por SHA-256. El reparador no borra proyectos, plugins ni librerías. El antivirus aplica su propia política de protección.</p>'};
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
apply([{id:152,tag_name:'v1.5.2',name:'PVLSE 1.5.2 · Reparación',body:'La reparación mantiene o restaura el motor original 1.5. El DAW muestra 1.5 y no incluye los cambios de audio, separadores y zoom de la versión retirada.'},{id:15,tag_name:'v1.5',name:'PVLSE 1.5',body:'El piano roll cambia las franjas con el zoom de Arrangement. Se recuperan los editores de los instrumentos y se corrige el reinicio del control Donk en Tripaloski Generator. Guarda el proyecto y cierra PVLSE antes de actualizar.'}]);
render(!!location.hash);
