from pathlib import Path
import gzip,hashlib,subprocess,json,os,pefile,sys
from check_locales import validate, CODES
validate()
base=Path(__file__).resolve().parent
root=base.parent
out=root/'Build'
out.mkdir(exist_ok=True)
redist=root/'UCRT'
game=root/'Payload'
dx=root/'DirectX'
def digest(data):return hashlib.sha256(data).hexdigest().upper()
def dependency(f):
    pe=pefile.PE(str(f),fast_load=True)
    assert pe.FILE_HEADER.Machine==332
    pe.parse_data_directories(directories=[1])
    return {d.dll.decode().lower():[n.name.decode() for n in d.imports if n.name] for d in pe.DIRECTORY_ENTRY_IMPORT}
deps=[dependency(f) for f in (game/'NexoBO1').glob('BO1-*.dll')]
assert len(deps)==2 and all('xinput9_1_0.dll' in d and 'steam_api.dll' in d for d in deps)
assert digest((game/'NexoBO1/steam_api.dll').read_bytes())=='FDAFB7C65EC7D4182B42BF92CC8671C68E4DC547CC6E613899D2618A47EB65DA'
bink=sorted(set(n for d in deps for n in d['binkw32.dll']))
s='namespace Nexo { internal static class Contents {\n'
s+='public static readonly string[] Bink={'+','.join(map(json.dumps,bink))+'};\n'
args=['/resource:'+str(base/'locales'/(code+'.txt'))+',locale.'+code for code in CODES]
for category,parent,files in [('Game',game,sorted(f for f in game.rglob('*') if f.is_file() and f.suffix!='.exe')+[game/'BlackOps.exe']),('Dx',dx,sorted(dx.iterdir())),('Ucrt',redist,sorted(redist.glob('*.dll')))]:
    if category=='Game':assert len(files)==24
    if category=='Game':
        # Match the renderer's asset table, including the V2 light bar.
        expected={'DualShock3','DualShock4','DualShock4V2','DualSense','DualSenseEdge','Xbox360','XboxOne','XboxSeries'}
        for stem in expected:
            raw=(game/'NexoBO1/BO1-Pads'/(stem+'.png')).read_bytes()
            assert raw[:8]==b'\x89PNG\r\n\x1a\n' and raw[16:24]==bytes.fromhex('0000060000000400') and raw[25]==6,stem
    if category=='Dx':assert len(files)==6
    if category=='Ucrt':assert len(files)>5
    s+='public static readonly Pieza[] '+category+'={\n'
    for i,f in enumerate(files):
        res=category+str(i)
        data=f.read_bytes()
        name=str(f.relative_to(parent))
        if category=='Ucrt':name='NexoBO1\\'+name
        dest=out/(res+'.gz')
        packed=gzip.compress(data,compresslevel=7,mtime=0)
        dest.write_bytes(packed)
        args.append('/resource:'+str(dest)+','+res)
        s+='new Pieza('+json.dumps(name)+',"'+res+'","'+digest(data)+'",'+str(len(data))+'L),\n'
    s+='};\n'
s+='} }\n'
(out/'Contenido.cs').write_text(s,encoding='utf-8')
csc=os.path.join(os.environ['WINDIR'],r'Microsoft.NET\Framework\v4.0.30319\csc.exe')
for name,entry,flags in [('Nexo-BO1-1.0.3.exe','Ventana',['/target:winexe','/win32manifest:'+str(base/'Nexo.manifest')]),('Ensayar.exe','Ensayar',['/target:exe','/define:TEST_NEXO'])]:
    file=(root/'Entrega' if entry=='Ventana' else out)/name
    inputs=[base/(n+'.cs') for n in ['Motor','Disco',entry,'Localization','Dialogs']]+[out/'Contenido.cs']
    if not inputs[2].exists():continue
    if entry=='Ensayar':inputs.append(base/'Ventana.cs');flags.append('/main:Nexo.Ensayar')
    cmds=[csc,'/nologo','/optimize+','/platform:x86','/codepage:65001','/out:'+str(file),'/r:System.Core.dll','/r:System.Windows.Forms.dll','/r:System.Drawing.dll']
    if (base/'Nexo.ico').exists():cmds+=['/win32icon:'+str(base/'Nexo.ico')]
    subprocess.run(cmds+flags+args+list(map(str,inputs)),check=True)
    print(file.name, file.stat().st_size,digest(file.read_bytes()))
