'use strict';
// BO1 prompt textures. Run from the repository with Node + sharp.
// Each drawing uses its own shape geometry. The material bank is BGRA, straight alpha.
const sharp = require('sharp');
const fs = require('node:fs');
const path = require('node:path');
const dest = path.resolve(__dirname, '../../assets');
const models = ['SwitchPro','JoyCon','SwitchPro2','JoyCon2','WiiUPro','WiiUGamePad','SteamDeck','SteamController','SteamController2'];
const fill = c => c.startsWith('#') || c==='none' ? c : 'url(#'+c+')';
const stops = colors => colors.split(' ').map((c,i,a)=>'<stop offset="'+i/(a.length-1)+'" stop-color="#'+c+'"/>').join('');
const linear = (id,colors)=>'<linearGradient id="'+id+'" x2="0" y2="1">'+stops(colors)+'</linearGradient>';
const radial = (id,colors,cx='.46',cy='.26')=>'<radialGradient id="'+id+'" cx="'+cx+'" cy="'+cy+'" r=".78">'+stops(colors)+'</radialGradient>';
const defs=[
    linear('edge','a5abb1 60676a 1f2327 080a0c'),
    linear('silver','ffffff eff2f2 c2c8ca a1aaae 798388'),
    linear('rubber','42464a 25282c 14171a 070809'),
    linear('groove','111215 020305 4e5357'),
    radial('slate','585c62 3a3d43 282c32 15171a'),
    radial('carbon','494e52 32373c 1c2024 101114'),
    radial('cap','61676a 3c3f43 27292d 1c1e20'),
    radial('concave','202226 282a2f 3f4448 777c7f','.52','.42'),
    radial('black','44474b 232527 08090b 000000'),
].join('');

const svg=(w,h,d,b,scale=1)=>`<svg xmlns="http://www.w3.org/2000/svg" width="${w*scale}" height="${h*scale}" viewBox="0 0 ${w} ${h}"><defs>${defs}</defs>${b?rect(0,0,w,h,0,b):''}${d}</svg>`;
const gr=(x,y,body,scale=1,angle=0)=>`<g transform="translate(${x} ${y}) rotate(${angle}) scale(${scale})">${body}</g>`;
const shape=(body,col,line='none',thickness=1)=>`<${body} fill="${fill(col)}" stroke="${fill(line)}" stroke-width="${thickness}" stroke-linejoin="round" stroke-linecap="round"/>`;
const rect=(x,y,w,h,r,col,line,t)=>shape(`rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}"`,col,line,t);
const disc=(x,y,r,col,line,t)=>shape(`circle cx="${x}" cy="${y}" r="${r}"`,col,line,t);
const p=(d,c,l,t)=>shape(`path d="${d}"`,c,l,t);
const txt=(x,y,label,size=24,col='#fff',weight=700)=>`<text text-anchor="middle" x="${x}" y="${y+size*.35}" font-family="Arial" font-size="${size}" font-weight="${weight}" fill="${col}">${label}</text>`;
const alpha=(s,a)=>`<g opacity="${a}">${s}</g>`;
const gloss=(r)=>alpha(p(`M${-r*.91} 0 A${r*.91} ${r*.91} 0 0 1 ${r*.91} 0 Q0 ${-r*.6} ${-r*.91} 0`,'#fff'),.16);
const cap=(label,color='carbon',ink='#fff')=>disc(0,2,59,'#050608')+disc(0,-1,57,color,'edge',2)+gloss(56)+txt(0,-1,label,label.length>1?46:73,ink);
const arrow=(x,y,a,c='#fff',s=1)=>gr(x,y,p('M0 -9 L11 6 H-11 Z',c),s,a);
const dirs=[0,180,-90,90];
const stick=(label,r=52)=>gr(0,0,disc(0,1,57,'groove')+disc(0,1,48,'cap','#888e92',2)+disc(0,0,38,'concave','#070809',1.8)+txt(0,-2,label,51),r/57);
function dpad(active=-1,split=false){
    const base=p('M-19 -58 H19 V-19 H58 V19 H19 V58 H-19 V19 H-58 V-19 H-19Z','carbon','edge',3);
    return (split?'':base)+dirs.map((angle,i)=>gr(0,0,(split?disc(0,-39,18,'carbon','edge',2):'')+arrow(0,-38,0,i===active?'#ffcf59':'#8b8e92',i===active?1.25:.86),1,angle)).join('');
}
const home=p('M-32 1 L0 -29 L32 1 L25 1 L25 26 H-25 V1Z','#ebebeb')+rect(-6,6,12,20,1,'#202328');
const view=rect(-29,-21,39,30,1,'none','#f0f2f4',6)+rect(-9,-9,39,30,1,'carbon','#fff',6);
const menu=[-16,0,16].map(y=>rect(-27,y-3,54,6,2,'#fff')).join('');
function glyph(m,k){
    const n=m<=5,joy=m===1||m===3,old=m===7,wii=m===4||m===5;
    let d='';
    if(k<4){
        const label=(n?'BAYX':'ABXY')[k];
        const tone=old?{A:'#a6f440',B:'#ff5549',X:'#63cfff',Y:'#ffed41'}[label]:'#f8fafc';
        d=cap(label,wii||!n?'black':m===2?'slate':'carbon',tone);
    }else if(k<6){
        if(n){
            const sign= k===4?'−':'+';
            if(joy)d=rect(-56,-16,112,32,4,'rubber','edge',2)+(k===5?rect(-16,-56,32,112,4,'rubber','edge',2):'')+txt(0,-1,sign,94);
            else if(wii)d=rect(-56,-39,112,78,38,'black','edge',3)+txt(0,-4,sign,84);
            else d=cap(sign);
        }
        else d=rect(-59,-36,118,72,34,'carbon','edge',3)+(old?arrow(0,0,k===4?-90:90,'#fff',2.2):k===4?view:menu);
    }else if(k<10){
        const label=(n?['L','R','ZL','ZR']:old?['LB','RB','LT','RT']:['L1','R1','L2','R2'])[k-6];
        const shell=k<8?'M-58 23 V-8 Q-58 -39 -20 -39 H39 Q58 -39 58 -21 V23 Q58 38 41 38 H-41 Q-58 38 -58 23Z':'M-50 -34 Q-50 -53 -32 -53 H25 Q50 -53 50 -27 V-4 Q50 30 14 53 H-40 Q-50 53 -50 41Z';
        d=`<g transform="scale(${k%2?-1:1} 1)">${p(shell,'silver','edge',2)}</g>`+txt(0,-3,label,label.length>1?48:56,'#12171b',900);
    }else if(k<12){
        d=old && k===11?disc(0,0,55,'rubber','edge',3)+txt(0,0,'RP',47):stick(k===10?'L':'R');
        if(m===3)d+=disc(0,0,54,'none',k===10?'#34c6fc':'#ff7958',4);
    }else if(k<16)d=dpad(k-12,joy);
    else if(k<24){
        const j=(k-16)%4;
        d=gr(0,0,stick(k<20?'L':'R',40),1)+gr(0,0,arrow(0,-52,0,'#ffdc76',1.1),1,dirs[j]);
    }else{
        const extra=[
          ['home','capture','L','R','ZL','ZR','+','−'],['SL','SR','SR','SL','home','capture','+','−'],
          ['GL','GR','C','home','capture','L','R','+'],['SL','SR','SR','SL','C','home','capture','+'],
          ['home','power','L','R','ZL','ZR','+','−'],['home','TV','power','L','R','ZL','ZR','+'],['L4','R4','L5','R5','LP','RP','more','STEAM'],
          ['LG','RG','LP','RP','STEAM','LT','RT','L'],['L4','R4','L5','R5','LP','RP','more','STEAM']
        ][m][k-24];
        if(extra==='home')d=disc(0,0,55,'carbon','edge',3)+home;
        else if(extra==='capture')d=rect(-49,-49,98,98,10,'carbon','edge',3)+disc(0,0,30,'#090a0b','#e1e3e5',4);
        else if(extra==='power')d=disc(0,0,55,'carbon','edge',3)+p('M-17 -24 A30 30 0 1 0 17 -24 M0 -35 V0','none','#fff',8);
        else if(extra==='more')d=rect(-59,-31,118,62,29,'carbon','edge',3)+[-26,0,26].map(x=>disc(x,0,8,'#fff')).join('');
        else if(extra==='STEAM')d=rect(-61,-30,122,60,29,'carbon','edge',2)+txt(0,0,extra,29);
        else if(extra==='LP'||extra==='RP')d=rect(-53,-53,106,106,old?53:13,'rubber','edge',3)+txt(0,0,extra,47);
        else if(extra==='C')d=rect(-51,-51,102,102,12,'carbon','edge',4)+txt(0,0,'C',68);
        else if(joy && k<28){
            d=rect(-58,-52,116,104,12,'rubber','edge',2)+txt(0,-16,extra,48)+txt(0,29,[0,2].includes(k-24)?'L':'R',32,'#ffce63');
        }else if(extra==='GL'||extra==='GR'||extra==='LG'||extra==='RG'){
            const side=k===24?1:-1;
            d='<g transform="scale('+side+' 1)">'+p('M-55 -14 Q-55 -39 -32 -41 L40 -52 Q55 -54 55 -34 V31 L-45 49 Q-55 49 -55 37Z','silver','edge',2)+'</g>'+txt(0,0,extra,48,'#171b1d',900);
        }else d=rect(-56,-43,112,86,15,'silver','edge',2)+txt(0,-1,extra,49,'#16181c',900);
    }
    return svg(128,128,gr(64,64,d),null,4);
}

// Edge-directed coverage on the antialiased outline. Search tangent runs on
// both sides of a stair step. Leave solid interiors and letterforms untouched.
function refineCoverage(pixels,n){
    const source=Buffer.from(pixels);
    const alpha=(x,y)=>source[(y*n+x)*4+3];
    for(let y=1;y<n-1;y++)for(let x=1;x<n-1;x++){
        const a=alpha(x,y);
        if(a<8||a>247)continue;
        const dx=alpha(x+1,y)-alpha(x-1,y),dy=alpha(x,y+1)-alpha(x,y-1);
        if(Math.max(Math.abs(dx),Math.abs(dy))<100)continue;
        const sx=Math.abs(dx)<Math.abs(dy)?1:0,sy=1-sx;
        let sum=0,weight=0;
        for(const sign of [-1,1])for(let j=1;j<=3;++j){
            const u=x+sign*j*sx,v=y+sign*j*sy;
            if(u<0||u>=n||v<0||v>=n)break;
            const b=alpha(u,v);
            if(Math.abs(a-b)>112)break;
            sum+=b*(4-j);weight+=4-j;
        }
        if(weight)pixels[(y*n+x)*4+3]=Math.round(.82*a+.18*sum/weight);
    }
}
async function build(){
    const atlas=[];
    for(let m=0;m<models.length;m++){
        for(let k=0;k<32;k++){
            const image=await sharp(Buffer.from(glyph(m,k))).ensureAlpha().png().toBuffer();
            for(const n of [128,64,32,16]){
                const b=await sharp(image).resize(n,n,{kernel:'lanczos3'}).raw().toBuffer();
                if(b.length!==4*n*n)throw Error('Expected RGBA');
                refineCoverage(b,n);
                for(let i=0;i<b.length;i+=4){const t=b[i];b[i]=b[i+2];b[i+2]=t;}
                atlas.push(b);
            }
        }
        console.log(models[m]);
    }
    fs.writeFileSync(path.join(dest,'BO1-Controls.bgra'),Buffer.concat(atlas));
}
build().catch(e=>{console.error(e);process.exitCode=1;});
