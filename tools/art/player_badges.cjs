// Run with Node and sharp. The game uses the eight prebuilt RGBA textures.
// Each digit has its own outline, without a dependency on installed fonts.
const fs = require('node:fs/promises');
const path = require('node:path');
const sharp = require('sharp');
const game = path.resolve(__dirname, '../../engine/overlay/src/win32/bo1_seats');
const masters = process.argv[2] && path.resolve(process.argv[2]);
const numerals = [
  'M39.5 36 L49 31 H56.5 V69 H47.6 V40 L39.5 44 Z',
  'M36 44 V39 Q36 29.5 50 29.5 Q64 29.5 64 39 V42 Q64 47 58 51 L47 60 L46 62 H64 V70 H36 V63 Q36 58 41 54 L52 45 Q54.5 43 54.5 41 V39.5 Q54.5 36.5 50 36.5 Q45.5 36.5 45.5 39.5 V44Z',
  'M36 42 V39 Q36 29.5 50 29.5 Q64 29.5 64 39 V42 Q64 47 59 49 Q64.5 50 64.5 56 V61 Q64.5 70.5 50 70.5 Q35.5 70.5 35.5 61 V57 H45 V60 Q45 63.5 50 63.5 Q55 63.5 55 60 V56.5 Q55 53 50 53 H45 V46 H50 Q54.5 46 54.5 42.5 V40 Q54.5 36.5 50 36.5 Q45.5 36.5 45.5 40 V42Z',
  'M34 53 L47.5 30 H61 V53 H65 V61 H61 V70 H52 V61 H34Z M43 53 H52 V37Z',
  'M37 30 H63 V38 H46 L45.5 46 Q48 43 54 43 Q64 43 64 52 V60 Q64 70.5 50 70.5 Q36 70.5 36 61 V57 H45.5 V60 Q45.5 63.5 50 63.5 Q54.5 63.5 54.5 60 V53 Q54.5 50 50 50 Q46 50 45.5 53 H36Z',
  'M63.5 42 H54 V40 Q54 36.5 50 36.5 Q45.5 36.5 45.5 40 V46 Q48 43 54 43 Q64 43 64 52 V61 Q64 70.5 50 70.5 Q36 70.5 36 61 V40 Q36 29.5 50 29.5 Q63.5 29.5 63.5 39Z M45.5 54 V60 Q45.5 63.5 50 63.5 Q54.5 63.5 54.5 60 V54 Q54.5 50.5 50 50.5 Q45.5 50.5 45.5 54Z',
  'M36 30 H64 V37 L51 70 H40.5 L54 38 H36Z',
  'M50 29.5 Q63.5 29.5 63.5 39 V43 Q63.5 47 59 49 Q64 51 64 56 V61 Q64 70.5 50 70.5 Q36 70.5 36 61 V56 Q36 51 41 49 Q36.5 47 36.5 43 V39 Q36.5 29.5 50 29.5Z M45.5 39.5 V43 Q45.5 46 50 46 Q54.5 46 54.5 43 V39.5 Q54.5 36 50 36 Q45.5 36 45.5 39.5Z M45 56.5 V60 Q45 63.5 50 63.5 Q55 63.5 55 60 V56.5 Q55 53 50 53 Q45 53 45 56.5Z'
];

// One 2.8 px bevel around a 26 px face at 1080p. Only the digit casts a glow.
// Keep both circles concentric so that the row inset is symmetric.
function badge(d) {
  return `<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512" viewBox="0 0 100 100">
<defs>
 <radialGradient id="body">
  <stop stop-color="#a0bcbc"/><stop offset=".22" stop-color="#8ca8a3"/>
  <stop offset=".43" stop-color="#748a87"/><stop offset=".58" stop-color="#586866"/>
  <stop offset=".72" stop-color="#41494b"/><stop offset=".79" stop-color="#353b3f"/>
  <stop offset=".798" stop-color="#30363a"/><stop offset=".822" stop-color="#292f33"/>
  <stop offset=".835" stop-color="#596365"/><stop offset=".858" stop-color="#596265"/>
  <stop offset=".891" stop-color="#4c5457"/><stop offset=".95" stop-color="#434a4e"/>
  <stop offset=".97" stop-color="#373e41"/><stop offset="1" stop-color="#242a2e"/>
 </radialGradient>
 <radialGradient id="sky" cx=".205" cy=".14" r=".47">
  <stop stop-color="#e1fcfb" stop-opacity=".39"/><stop offset=".21" stop-color="#d7f3ef" stop-opacity=".19"/>
  <stop offset=".52" stop-color="#95aeb0" stop-opacity=".13"/><stop offset="1" stop-color="#819391" stop-opacity="0"/>
 </radialGradient>
 <radialGradient id="right" cx=".85" cy=".18" r=".24">
  <stop stop-color="#e7f9ff" stop-opacity=".23"/><stop offset="1" stop-color="#9fb7ba" stop-opacity="0"/>
 </radialGradient>
 <radialGradient id="low" cx=".52" cy=".949" r=".34">
  <stop stop-color="#e4f5f3" stop-opacity=".16"/><stop offset=".6" stop-color="#c4d3da" stop-opacity=".07"/>
  <stop offset="1" stop-color="#9ea9b4" stop-opacity="0"/>
 </radialGradient>
 <linearGradient id="glint" x1=".22" y1=".05" x2=".69" y2=".97">
  <stop stop-color="#d5edeb" stop-opacity=".62"/><stop offset=".24" stop-color="#8fa5a6" stop-opacity="0"/>
  <stop offset=".8" stop-color="#181d20" stop-opacity=".13"/><stop offset="1" stop-color="#c4d1d4" stop-opacity=".42"/>
 </linearGradient>
 <linearGradient id="ink" x2="0" y2="1">
  <stop stop-color="#e1f9fa"/><stop offset=".24" stop-color="#f7ffff"/><stop offset=".82" stop-color="#f7ffff"/><stop offset="1" stop-color="#ceeeed"/>
 </linearGradient>
 <filter id="wide" x="-300%" width="700%" y="-200%" height="500%"><feGaussianBlur stdDeviation="7.8"/></filter>
 <filter id="soft" x="-150%" width="400%" y="-100%" height="300%"><feGaussianBlur stdDeviation="2.1"/></filter>
 <path id="digit" fill-rule="evenodd" d="${d}"/>
</defs>
<circle cx="50" cy="50" r="47.5" fill="url(#body)"/>
<circle cx="50" cy="50" r="47.5" fill="url(#sky)"/>
<circle cx="50" cy="50" r="47.5" fill="url(#right)"/>
<circle cx="50" cy="50" r="47.5" fill="url(#low)"/>
<circle cx="50" cy="50" r="46.1" fill="none" stroke="url(#glint)" stroke-width="1"/>
<g transform="translate(50 50) scale(1.10) translate(-50 -50)" xmlns:xlink="http://www.w3.org/1999/xlink">
 <use xlink:href="#digit" fill="#c6fffc" stroke="#c6fffc" stroke-width="3.8" opacity=".41" filter="url(#wide)"/>
 <use xlink:href="#digit" fill="#cfffff" stroke="#e0ffff" stroke-width="1.3" opacity=".31" filter="url(#soft)"/>
 <use xlink:href="#digit" fill="url(#ink)" stroke="#efffff" stroke-width=".3" stroke-linejoin="round"/>
</g></svg>`;
}

async function build() {
  await fs.mkdir(game, { recursive: true });
  if (masters) await fs.mkdir(masters, { recursive: true });
  const icons = [], atScale = [], pair = [];
  for (const [i, d] of numerals.entries()) {
    const svg = badge(d);
    const raster = n => sharp(Buffer.from(svg), {density: 144}).resize(n, n).png({compressionLevel: 9}).toBuffer();
    const name = 'player-' + (i + 1);
    await fs.writeFile(path.join(game, name + '.png'), await raster(256));
    if (masters) {
      await fs.writeFile(path.join(masters, name + '.svg'), svg);
      await fs.writeFile(path.join(masters, name + '.png'), await raster(512));
      // The lobby allocates 15 units out of a 16-unit row in 480-line UI space.
      const cell = await raster(Math.round(15 * 1080 / 480));
      icons.push({input: await raster(132), top: 12 + 146 * Math.floor(i/4), left: 16 + 146*(i%4)});
      atScale.push({input: cell, top: 13, left: 13 + 46 * i});
      if (i < 2) pair.push({input: cell, top: 11 + i * 36, left: 14});
    }
  }
  if (masters) {
    const render = (file, width, height, list) =>
      sharp({create:{width,height,channels:3,background:'#c2e0e3'}})
        .composite(list).png().toFile(path.join(masters,file));
    await render('preview.png', 602, 302, icons);
    await render('1080p.png', 382, 60, atScale);
    await render('pair.png', 62, 96, pair);
  }
}
build().catch(e => { console.error(e); process.exitCode = 1; });
