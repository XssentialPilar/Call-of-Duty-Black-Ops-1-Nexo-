"""Test ZM/MP keyboard layers and clipboard routing in an isolated Win32 process.

Requires Python 3, pefile and an x86 MSVC toolchain. Pass the reconstructed
engine directory, which provides ui/keycodes.h. The rest comes from the overlay.
"""
import argparse
from pathlib import Path
from hashlib import sha256
import os,subprocess,tempfile
import pefile

here = Path(__file__).resolve().parent
src = here.parents[1] / 'engine/overlay/src'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('engine',type=Path)
args = parser.parse_args()
if not __debug__:
    raise SystemExit("Enable Python assertions for this test.")
work = tempfile.TemporaryDirectory(prefix='nexo-keyboard-')
out = Path(work.name)

def log(line):
    print(line,flush=True)
def load(name):
    p=src/name
    data=p.read_bytes()
    log(f'{p.name} {sha256(data).hexdigest()}')
    return data.decode('utf-8-sig').replace('\r\n','\n')
def section(text,first,next):
    i = text.index(first)
    return text[i:text.index(next,i+len(first))]
def func(text,first):
    i = text.index(first)
    return text[i:text.index('\n}',i)+2]+'\n'
def line(text,first):
    return next(l for l in text.splitlines(keepends=True) if l.startswith(first))
def write(name,data):
    (out/name).write_bytes(data.encode('utf-8'))
write('keyboard.inl',load('ui/bo1_lan_keyboard.inl'))
for inc in ['bo1_keyboard_layouts.inl', 'bo1_keyboard_pages.inc']:
    write(inc, load('ui/'+inc))
write('bo1_network_version.h',load('client/bo1_network_version.h'))
write('protocol.h',load('client/bo1_lan_protocol.h'))
write('keycodes.h',load(args.engine.resolve()/'src/ui/keycodes.h'))
write('copy.inl',func(load('client/bo1_online.cpp'),'bool copyName(const char *name){'))
write('secret.inl',section(load('ui/bo1_room.inl'),'struct LanSecret {','static StagedRoomSecret hostSecret;'))
a=load('ui/bo1_online_access.inl')
write('access.inl', func(a,'static void entered(')+func(a,'static void edit(){'))
p=load('ui/bo1_lan_party.inl')
write('state.inl',''.join(line(p,k) for k in [
'enum class Page ', 'static Page page=', 'static LanSecret typing;', 'static bool password(){',
'static char manual[', 'static constexpr int backBtn=', 'static bool editing(){', 'enum class Cue ', 'static int hovered=']))
# Keep the original profile confirmation and the physical / gamepad dispatch.
# Omit unrelated lobby actions and mouse hit testing.
write('dispatch.inl',func(p,'static void navigate(')+
      section(p,'static void confirm(){','    if(page==Page::HostKey){')+
      section(p,'    if(!validName(draft))','    if(action==Action::Create){create();')+
      '    assert(false);\n}\n'+
      section(p,'static bool key(int k,int down){','    if(k==K_MOUSE1){')+
      section(p,'    message[0]=0;\n    if(k==K_BUTTON_B','    const bool ok=k==K_ENTER')+
      '    assert(false);return false;\n}\n')
vswhere = Path(os.environ['ProgramFiles(x86)']) / 'Microsoft Visual Studio/Installer/vswhere.exe'
vs = subprocess.check_output([str(vswhere), '-latest', '-products', '*', '-requires',
    'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath', '-utf8'],
    encoding='utf-8-sig').strip()
vc = Path(vs) / 'VC/Auxiliary/Build/vcvarsall.bat'
if not vs or not vc.is_file():
    raise SystemExit("MSVC x86 tools are required")
env=dict(os.environ,TEMP=str(out),TMP=str(out))
write('keyboard.cpp',(here/'keyboard.cpp').read_text('utf-8'))
def run(args):
    proc=subprocess.run(args,cwd=out,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=45)
    log(proc.stdout.decode('utf-8',errors='replace').strip())
    proc.check_returncode()
for mode in ('MP','SP'):
    log('Win32 '+('ZM' if mode=='SP' else 'MP'))
    exe='keyboard-'+mode+'.exe'
    write('verify.cmd','@echo off\r\nsetlocal\r\ncall "'+str(vc)+'" x86 >nul || exit /b 1\r\ncl /nologo /std:c++17 /utf-8 /O2 /W4 /wd4505 /WX /EHsc /UNDEBUG /DKISAK_'+mode+' /Fe:'+exe+' keyboard.cpp || exit /b 1\r\n')
    run(['cmd.exe','/d','/c','verify.cmd'])
    with pefile.PE(str(out/exe)) as pe:
        modules={d.dll.decode('ascii').lower() for d in pe.DIRECTORY_ENTRY_IMPORT}
        symbols={i.name.decode('ascii') for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports if i.name}
        assert pe.FILE_HEADER.Machine==0x14c
        assert 'user32.dll' not in modules and 'advapi32.dll' not in modules
        assert not any('clipboard' in s.lower() or s.startswith('Reg') for s in symbols)
        log('PASS No clipboard, USER32, registry or ADVAPI imports. Imports: '+', '.join(sorted(modules)))
    run([str(out/exe)])
log('PASS Win32 MP and ZM isolated clipboard regression')
