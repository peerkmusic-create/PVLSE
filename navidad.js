/* PVLSE · Decoración de diciembre y Reyes. No interviene en el audio ni en el carrusel. */
(() => {
  'use strict';
  const date = new Date();
  const month = date.getMonth();
  if (month !== 11 && !(month === 0 && date.getDate() <= 6)) return;

  const hero = document.querySelector('#interfaz, .mast');
  const menu = document.querySelector('header nav');
  if (!hero || !menu) return;
  document.documentElement.classList.add('navidad');

  const repeat = (n, draw) => Array.from({length: n}, (_, i) => draw(i)).join('');
  const art = 'aria-hidden="true" focusable="false"';
  const ice = '#fff6df', red = '#ff452b', mint = '#82ffbe', gold = '#ffbd66';

  // El perfil del abeto se dibuja con segmentos de vúmetro.
  function fir(x, y, size, color) {
    const rows = [1, 3, 5, 7, 5, 7, 9, 11, 9, 11, 13, 15];
    return `<g transform="translate(${x} ${y}) scale(${size})" fill="${color}">
      <path d="M-3 -1h6v5h-6z"/>
      ${rows.map((n, i) => `<path d="M${-n*1.65} ${-36+i*3}h${n*3.3}" stroke="currentColor"
        color="${color}" stroke-width="2.3" stroke-dasharray="2.55 .75"/>`).join('')}
      <path fill="${gold}" d="M0 -49l1.6 4.7H7l-4.3 3.2 1.6 5-4.3-3-4.3 3 1.6-5L-7-44.3h5.4Z"/>
      <path fill="${ice}" d="M-5-27h3v3h-3zM6-18h3v3H6zM-12-9h3v3h-3zM3-6h3v3H3z"/>
    </g>`;
  }

  const wave = repeat(137, i => {
    const x = (i - 68) * 4;
    if (Math.abs(x) < 33 || Math.abs(x+74)<18 || Math.abs(x-95)<21) return '';
    const h = Math.round(1 + (1 - Math.abs(x)/280) * (3+12*Math.sin(i*1.71)**2) * (.2+.8*Math.cos(i*.13)**2));
    return `<path d="M${x} ${-h}v${2*h}" opacity="${Math.min(.9, (280-Math.abs(x))/100)}"/>`;
  });
  menu.insertAdjacentHTML('beforebegin', `<span class="noel-band" aria-hidden="true">
    <svg ${art} viewBox="-280 0 560 58" preserveAspectRatio="xMidYMid slice">
      <g transform="translate(0 39)" stroke="${red}" stroke-width="2.2">${wave}</g>
      ${fir(0,51,1,mint)}<g class="noel-side">${fir(-74,44,.53,gold)}${fir(95,46,.65,red)}</g>
      <g fill="${ice}">${[-162,-106,-41,36,65,136,188].map((x,i) =>
        `<path transform="translate(${x} ${14+(i*7)%14}) scale(${i%2?.55:1})" d="M0-5l1 4 4 1-4 1-1 4-1-4-4-1 4-1Z"/>`).join('')}</g>
    </svg></span>`);

  // Las dos capas de nieve quedan detrás de los textos y de los controles.
  const flakes = repeat(64, i => {
    const x = (i * 193 + i*i*19) % 491, y = (i * 139 + i*i*7) % 307;
    return i%13 === 0
      ? `<path transform="translate(${x} ${y})" d="M0-5l.9 4.1L5 0 .9.9 0 5-.9.9-5 0-.9-.9Z"/>`
      : `<circle cx="${x}" cy="${y}" r="${[.68,1,1.35,.8,1.1][i%5]}" opacity="${.28+(i%6)/8}"/>`;
  });
  const crystals = repeat(6, i => `<path transform="rotate(${i*60})" d="M0 0V-29M-9-24l9 9 9-9M-6-11l6 5 6-5"/>`);
  hero.insertAdjacentHTML('afterbegin', `<span class="noel-sky" aria-hidden="true">
    <svg ${art} width="100%" height="100%">
      <defs>
        <pattern id="nv-snow" width="495" height="312" patternUnits="userSpaceOnUse" fill="${ice}">${flakes}</pattern>
        <g id="nv-crystal" fill="none" stroke="currentColor" stroke-width="3.6" stroke-linecap="square">${crystals}</g>
      </defs>
      <rect width="100%" height="100%" fill="url(#nv-snow)"/>
    </svg>
    <svg ${art} width="100%" height="100%"><rect width="100%" height="100%" fill="url(#nv-snow)"/></svg>
    <span class="noel-flight">
      <svg ${art} viewBox="0 0 240 57" fill="${ice}">
        <defs>
          <g id="nv-deer">
            <g stroke="currentColor" stroke-width="2.8" stroke-linecap="round" stroke-linejoin="round" fill="none">
              <path class="nv-rear" d="M19 26l-6 10-11 3M22 28l-3 9 5 5"/>
              <path class="nv-front" d="M35 26l9 9 10-2M34 28l5 8-4 5"/>
            </g>
            <path d="M14 24 8 18q6 0 9 4c7-6 15 1 21-4l6-8-4-4 7 2q4-3 8 2l6 2-1 4h-9l-7 11q-5 7-14 4l-7-1c-10 5-12-3-9-6Z"/>
            <path d="M49 10 46 5l-7-2-2-2m9 4-1-4m6 8 3-5 4-1m-4 1V1"
              stroke="currentColor" stroke-linecap="round" stroke-width="1.9" fill="none"/>
            <path d="M42 14l7 5" stroke="${red}" stroke-width="3"/>
          </g>
        </defs>
        <g color="${ice}">
          <path d="M72 27Q105 41 146 24Q179 31 220 17" stroke="currentColor" stroke-width="1.4" fill="none"/>
          <g transform="translate(100 8)"><use href="#nv-deer"/></g>
          <g transform="translate(173 1)">
            <use href="#nv-deer"/>
            <circle cx="61" cy="13" r="2.6" fill="${red}"/>
          </g>
        </g>
        <path d="M22 33q-1-11 10-14l-3-6 10 1-2 5q9 3 10 14Z"/>
        <path d="M43 35q2-16 13-16l8 3 10 4-2 5-11-2 4 9Z" fill="${red}"/>
        <path d="M53 15q10-4 12 3l4 2-3 2-2 6q-8-2-11-13Z"/>
        <path d="M49 14q-1-4-9 1Q54-4 64 12Z" fill="${red}"/>
        <path d="M49 13l16-2 1 4-17 2Z"/>
        <circle cx="40" cy="15" r="3"/><circle cx="74" cy="27" r="2.6"/>
        <path d="M19 29h25l8 6h21l7-7h9Q86 46 68 46H39q-12-1-13-12Z" fill="${red}"/>
        <path d="M19 29h25l8 6h21l7-7h9M40 46l-3 6m34-6-3 6m-43 0h53q12 0 15-9"
          fill="none" stroke="${ice}" stroke-width="2.5" stroke-linecap="round"/>
        <path d="M11 24l1 5 5 1-5 1-1 5-1-5-5-1 5-1Z"/>
        <circle cx="3" cy="41" r="1.5"/><circle cx="18" cy="44" r="1"/>
      </svg>
    </span>
  </span>`);

  // Bolas de laca roja, vinilo y cristal suspendidas del borde de la cabecera.
  const cord = (x, y) => `<g transform="translate(${x} ${y})">
    <path d="M0-240V-6" stroke="#f8c37a" stroke-width="1" vector-effect="non-scaling-stroke"/>
    <circle cy="-5" r="3" stroke="${gold}" fill="none" stroke-width="1.5"/>
    <path d="M-7 4v-6H7v6Z" fill="${gold}"/><path d="M-4-2v6m4-6v6m4-6v6" stroke="#895124" stroke-width="1.5"/>
  </g>`;
  hero.insertAdjacentHTML('beforeend', `<svg class="noel-records" ${art} viewBox="0 0 200 122">
    <defs>
      <radialGradient id="nv-lacquer" cx=".28" cy=".2" r=".88">
        <stop stop-color="#ff8156"/><stop offset=".37" stop-color="#ff361f"/>
        <stop offset=".79" stop-color="#b40410"/><stop offset="1" stop-color="#5a0910"/>
      </radialGradient>
      <linearGradient id="nv-vinyl" x1="0" y1="0" x2="1" y2="1">
        <stop stop-color="#0b0909"/><stop offset=".43" stop-color="#312528"/>
        <stop offset=".5" stop-color="#876652"/><stop offset=".57" stop-color="#302327"/>
        <stop offset="1" stop-color="#0b0909"/>
      </linearGradient>
    </defs>
    ${cord(33,22)}${cord(107,39)}
    <g transform="translate(33,53)">
      <circle r="29" fill="url(#nv-vinyl)" stroke="${gold}" stroke-width="2"/>
      ${repeat(5, i => `<circle r="${14+3*i}" fill="none" stroke="#ffc689" stroke-opacity=".55" stroke-width=".7"/>`)}
      <path d="M-26-8a27.2 27.2 0 0 1 11-15l8.4 13A12 12 0 0 0-11.5-3.5Z" fill="${ice}" opacity=".72"/>
      <circle r="11.5" fill="${red}"/><circle r="5" fill="${ice}"/><circle r="2" fill="#12110e"/>
    </g>
    <g transform="translate(107,80)">
      <circle r="40" fill="url(#nv-lacquer)" stroke="#ff6a3d" stroke-width="1.4"/>
      <circle r="35.5" fill="none" stroke="#ffe0a6" stroke-opacity=".78" stroke-dasharray="1 3"/>
      <use href="#nv-crystal" color="${ice}"/>
      <circle r="4" fill="${red}" stroke="${ice}" stroke-width="2"/>
      <path d="M-34-16a37 37 0 0 1 19-18" fill="none" stroke="#ffdbc0" stroke-width="3"/>
    </g>
    <path d="M174-240V33" stroke="${gold}" stroke-width="1" vector-effect="non-scaling-stroke"/>
    <use href="#nv-crystal" transform="translate(174 56) scale(.8)" color="${ice}"/>
    <path fill="${gold}" d="M158 88l1.6 7.4L167 97l-7.4 1.6L158 106l-1.6-7.4L149 97l7.4-1.6Z"/>
    <path fill="${ice}" d="M51 88l1 5 5 1-5 1-1 5-1-5-5-1 5-1Z"/>
  </svg>`);

  document.querySelectorAll('#descargas .full16, #descargas .patch161').forEach(panel => {
    panel.insertAdjacentHTML('beforeend', `<svg class="noel-seal" ${art} viewBox="-33 -33 66 66"><use href="#nv-crystal"/></svg>`);
  });
})();
