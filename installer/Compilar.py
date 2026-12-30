from pathlib import Path
import gzip,hashlib,subprocess,json,os,pefile,sys
import xml.etree.ElementTree as ET
from check_locales import validate, CODES
validate()
if set(sys.argv[1:]) - {"--native-audio-only", "--test-only"}:
    raise SystemExit("Unknown build option")
test_only = "--test-only" in sys.argv
native_audio_only = "--native-audio-only" in sys.argv
base=Path(__file__).resolve().parent
root=base.parent
out=root/'Build'
out.mkdir(exist_ok=True)
redist=root/'UCRT'
game=root/'Payload'
dx=root/'DirectX'
version=ET.parse(base/'Nexo.manifest').find('{urn:schemas-microsoft-com:asm.v1}assemblyIdentity').get('version')
parts=tuple(map(int,version.split('.')))
assert len(parts)==4 and parts[-1]==0,version
release='.'.join(map(str,parts[:3]))
def check_version(path):
    with pefile.PE(str(path)) as pe:
        info=pe.VS_FIXEDFILEINFO[0]
        for high,low in ((info.FileVersionMS,info.FileVersionLS),(info.ProductVersionMS,info.ProductVersionLS)):
            assert (high>>16,high&65535,low>>16,low&65535)==parts,(path.name,version)
check_version(game/'BlackOps.exe')
bridge=[('bo1_audio_hook_x86.dll',0x14c),('bo1_spatial_daemon_x64.exe',0x8664),('libmysofa.dll',0x8664)]
if native_audio_only:
    if any((game/'NexoBO1'/n).exists() for n,_ in bridge) or b'NEXO-LOCAL-NATIVE-01' not in (game/'BlackOps.exe').read_bytes():
        raise SystemExit("Expected a native audio payload and launcher")
for name,arch in [('BO1-Languages.dll',0x14c)] + ([] if native_audio_only else bridge):
    with pefile.PE(str(game/'NexoBO1'/name),fast_load=True) as image:
        assert image.FILE_HEADER.Machine==arch,(name,arch)
def digest(data):return hashlib.sha256(data).hexdigest().upper()
def dependency(f):
    pe=pefile.PE(str(f),fast_load=True)
    assert pe.FILE_HEADER.Machine==332
    pe.parse_data_directories(directories=[1])
    return {d.dll.decode().lower():[n.name.decode() for n in d.imports if n.name] for d in pe.DIRECTORY_ENTRY_IMPORT}
modes=('BO1-Story.dll','BO1-Multiplayer.dll')
assert {f.name for f in (game/'NexoBO1').glob('BO1-*.dll')}=={*modes,'BO1-Languages.dll'}
deps=[dependency(game/'NexoBO1'/f) for f in modes]
assert set(dependency(game/'NexoBO1/BO1-Languages.dll'))=={'bcrypt.dll','kernel32.dll'}
assert len(deps)==2 and all('xinput9_1_0.dll' in d and 'steam_api.dll' in d for d in deps)
assert digest((game/'NexoBO1/steam_api.dll').read_bytes())=='FDAFB7C65EC7D4182B42BF92CC8671C68E4DC547CC6E613899D2618A47EB65DA'
bink=sorted(set(n for d in deps for n in d['binkw32.dll']))
s='namespace Nexo { internal static class Contents {\n'
s+='public static readonly string[] Bink={'+','.join(map(json.dumps,bink))+'};\n'
args=['/resource:'+str(base/'locales'/(code+'.txt'))+',locale.'+code for code in CODES]
# This exact MP capture is framed at display time; never copy it into the game.
banner=base/'mp-host-root.png'
with banner.open('rb') as source:
    header=source.read(24)
if header[:8]!=b'\x89PNG\r\n\x1a\n' or header[16:24]!=bytes.fromhex('00000500000002d0'):
    raise SystemExit('Expected a 1280x720 MP capture for the setup header.')
args.append('/resource:'+str(banner)+',setup.mp')
executables = ([] if native_audio_only else [game/'NexoBO1/bo1_spatial_daemon_x64.exe']) + [game/'BlackOps.exe']
if set(game.rglob('*.exe')) != set(executables):
    raise SystemExit("Unexpected executable set in payload")
for category,parent,files in [('Game',game,sorted(f for f in game.rglob('*') if f.is_file() and f.suffix!='.exe') + executables),('Dx',dx,sorted(dx.iterdir())),('Ucrt',redist,sorted(redist.glob('*.dll')))]:
    if category=='Game':
        folder=game/'NexoBO1/Languages'
        catalogs=sorted(folder.rglob('*.str'))
        assert len(files)==(45 if native_audio_only else 48)+len(catalogs),len(files)
        tags={'en-US','fr-FR','de-DE','it-IT','pt-BR','nl-NL','tr-TR','pl-PL','ru-RU','uk-UA','ko-KR','ja-JP','zh-CN','es-419'}
        assert {f.parent.parent.name for f in catalogs}==tags
        assert all(f.parent.name in ('localizedstrings','subtitles','extensions') and len(f.relative_to(folder).parts)==3 for f in catalogs)
        sub_tags=tags-{'en-US'}
        present={f.parent.parent.name for f in catalogs if f.parent.name=='subtitles'}
        if test_only:
            sub_tags=present
        assert present==sub_tags
        for lang in sub_tags:
            directory=folder/lang/'subtitles'
            assert len(list(directory.glob('*.str')))==17
            assert all((directory/n).is_file() for n in ('vidsubtitles.str','cuba.str','frontend.str'))
        assert all((folder/lang/'extensions/nexo.str').is_file() for lang in tags)
        assert all((folder/lang/'localizedstrings/menu.str').is_file() for lang in tags-{'en-US'})
    if category=='Game':
        assert (game/'NexoBO1/BO1-Controls.bgra').stat().st_size==9*32*4*sum(n*n for n in (128,64,32,16))
        # Match the renderer's asset table, including the V2 light bar.
        expected={'DualShock3','DualShock4','DualShock4V2','DualSense','DualSenseEdge','Xbox360','XboxOne','XboxSeries','SwitchPro','JoyCon','SwitchPro2','JoyCon2','WiiUPro','WiiUGamePad','SteamDeck','SteamController','SteamController2'}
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
# Target the .NET 4.0 Client API surface even on a 4.8 build machine.
ref=Path(os.environ.get('ProgramFiles(x86)',os.environ['ProgramFiles'])) / r'Reference Assemblies\Microsoft\Framework\.NETFramework\v4.0\Profile\Client'
if not (ref/'mscorlib.dll').is_file():
    raise SystemExit('Install .NET Framework 4.0 targeting pack (Client Profile).')
refs=['/noconfig','/nostdlib+']+['/reference:'+str(ref/(lib+'.dll')) for lib in
    ('mscorlib','System','System.Core','System.Windows.Forms','System.Drawing')]
edition = "-AudioNativo" if native_audio_only else ""
for name,entry,flags in [(f'Nexo-BO1-{release}{edition}.exe' ,'Ventana',['/target:winexe','/win32manifest:'+str(base/'Nexo.manifest')]),('Ensayar.exe','Ensayar',['/target:exe','/define:TEST_NEXO'])]:
    if test_only and entry!='Ensayar':continue
    file=(root/'Entrega' if entry=='Ventana' else out)/name
    inputs=[base/(n+'.cs') for n in ['Motor','Disco',entry,'Localization','Dialogs','TurnSettings','Packs']]+[out/'Contenido.cs']
    if not inputs[2].exists():continue
    if entry=='Ensayar':inputs.extend([base/'Ventana.cs',base/'AudioTests.cs']);flags.append('/main:Nexo.Ensayar')
    cmds=[csc,'/nologo','/optimize+','/platform:x86','/codepage:65001','/out:'+str(file)]+refs
    if (base/'Nexo.ico').exists():cmds+=['/win32icon:'+str(base/'Nexo.ico')]
    # Hundreds of loose StringEd resources exceed CreateProcess's command
    # line limit. CSC expands a response file, including paths with spaces.
    rsp=out/'payload.rsp'
    rsp.write_text('\n'.join('"'+item+'"' for item in args)+'\n',encoding='utf-8-sig')
    subprocess.run(cmds+flags+['@'+str(rsp)]+list(map(str,inputs)),check=True)
    check_version(file)
    with pefile.PE(str(file),fast_load=True) as pe:
        oh=pe.OPTIONAL_HEADER
        if pe.FILE_HEADER.Machine!=0x14c or (oh.MajorSubsystemVersion,oh.MinorSubsystemVersion)>(5,1):
            raise SystemExit('Setup requires a CLR 4 x86 image compatible with the XP loader')
    print(file.name, file.stat().st_size,digest(file.read_bytes()))
