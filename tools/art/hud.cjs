// Original paths traced from the supplied HUD references. Alpha is straight.
// Run with Node and sharp. Keep the resource order in sync with bo1_sampling.
const fs = require('node:fs/promises')
const path = require('node:path')
const sharp = require('sharp')
const target = path.resolve(__dirname, '../../engine/overlay/src/win32/bo1_hud')
const shield = '<path d="M1.5 1.5H98.5V70L50 98.3 1.5 70Z" stroke="white" stroke-width="3" fill="black"/>'
const letter = (x,d) => '<path transform="translate('+x+' 11)" d="'+d+'"/>'
const e = 'M0 0H9V3H3V12H8V15H3V24H9V27H0Z'
const v = 'M0 0H3L6 21 9 0H12L7.4 27H4.6Z'
const icons = {
  'specialty_2x_zombies': shield + '<path d="M15 25Q20 20 30 20C49 20 51 35 41 44L28 55H46V63H14V56L33 39Q43 26 26 29Q22 30 18 33Z M48 31H59L66.5 41 74 31H85L73 46.5 86 63H74L66.5 52.5 59 63H47L60 47Z"/>',
  'specialty_instakill_zombies': shield + '<path fill-rule="evenodd" d="M50 6C31 6 17 17 17 37Q17 45 20 51L20 62Q21 68 34 69L36 79 44 84V78H47V85L53 85V78H56V84L64 79 66 69Q79 68 80 62L80 51Q83 45 83 37C83 17 69 6 50 6Z M27 49Q33 45 44 50Q47 62 36 63C28 64 24 57 27 49Z M73 49Q67 45 56 50Q53 62 64 63C72 64 76 57 73 49Z M50 60L55 71 50 69 45 71Z"/>',
  'waypoint_revive': '<path fill="black" d="M0 0H100V47L50 100 0 47Z"/>' +
    letter(8,'M0 0H7Q11 0 11 5V10Q11 13 8 14L12 27H8L4.5 15H3V27H0Z M3 3V12H6Q8 12 8 10V5Q8 3 6 3Z') +
    letter(25,e)+letter(39,v)+letter(55,'M0 0H3V27H0Z')+letter(62,v)+letter(79,e) +
    '<path d="M7 46H93L50 90Z"/><path stroke="black" opacity=".25" stroke-width="1.6" d="M8 53H92 M15 60H85 M20 67H80 M28 74H72 M36 81H64"/>',
  'death_headshot': '<circle cx="50" cy="50" r="46" fill="#070405" stroke="black" stroke-width="4"/><circle cx="50" cy="50" r="38" stroke="#c00" fill="none" stroke-width="5"/><path d="M50 21C32 21 28 35 30 51L33 63 42 70 39 77 21 83Q50 103 79 83L61 77 58 70 67 63 70 51C72 35 68 21 50 21Z"/><path stroke="#ae0000" stroke-width="5" d="M50 3V96 M4 50H96"/>'
}
async function build() {
  await fs.mkdir(target,{recursive:true})
  for(const [name,shape] of Object.entries(icons)){
    const svg='<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 100 100" fill="white" fill-rule="evenodd">'+shape+'</svg>\n'
    const png=await sharp(Buffer.from(svg)).resize(256,256,{kernel:'lanczos3'}).png().toBuffer()
    const info=await sharp(png).metadata()
    if(!info.hasAlpha || info.width!==256 || info.height!==256) throw Error(name)
    await fs.writeFile(path.join(target,name+'.png'),png)
    await fs.writeFile(path.join(target,name+'.svg'),svg)
  }
}
build().catch(error=>{console.error(error);process.exitCode=1})
