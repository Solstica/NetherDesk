"""Compile exact previously tested Auto menu against this run's actual CrossDesk.exe hash."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import subprocess
import zipfile

HERE = Path(__file__).resolve().parent
VERSION = '1.7.14-1'
ORIGINAL_PIN = 'f0022aba4cfb5e987ad5d708458ca496610f25e5eabcf8e22fdb9223944abfa9'

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source',required=True,type=Path)
    p.add_argument('--output',required=True,type=Path)
    a=p.parse_args()
    source=a.source.resolve()
    out=a.output.resolve()
    out.mkdir(exist_ok=False,parents=True)
    native=source/'apps/desktop/scripts/windows'/f'crossdesk-win-x64-portable-{VERSION}.zip'
    with zipfile.ZipFile(native) as z:
        exe=[item for item in z.infolist() if item.filename.lower()=='crossdesk.exe']
        if len(exe)!=1: raise ValueError('Expected unique portable CrossDesk.exe')
        digest=hashlib.sha256(z.read(exe[0])).hexdigest()
    base=HERE/'mode-launcher'
    template=(base/'ModeLauncher.cs').read_text(encoding='utf-8')
    if template.count(ORIGINAL_PIN)!=1 or not re.fullmatch(r'[a-f0-9]{64}',digest):
        raise ValueError('Unexpected launcher baseline or target digest')
    generated=out/'ModeLauncher.generated.cs'
    generated.write_text(template.replace(ORIGINAL_PIN,digest),encoding='utf-8')
    csc=Path(os.environ['SystemRoot'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
    options=['/nologo','/optimize+','/target:exe','/platform:x64',f'/win32manifest:{base/"asInvoker.manifest"}']
    def compile(name, entry, files, service=False):
        args=[str(csc),*map(str,options),f'/main:{entry}',f'/out:{out/name}']
        if service: args.append('/r:System.ServiceProcess.dll')
        subprocess.run([*args,*map(str,files)],check=True)
    compile('NetherDesk-Modes.exe','MenuProgram',[generated],True)
    compile('mode-fixture.exe','LauncherFixture',[generated,base/'Fixture.cs'],True)
    compile('profile-stub.exe','Stub',[base/'Stub.cs'])
    (out/'MODE-LAUNCHER-PIN.json').write_text(json.dumps({'target_crossdesk_sha256':digest,
        'launcher_sha256':hashlib.sha256((out/'NetherDesk-Modes.exe').read_bytes()).hexdigest(),
        'source_template_revision':'17bca2a0fcb1da64f3ca3f145cc86ffcb324f63f',
        'route':'Auto only, ordinary-user asInvoker'},indent=2)+'\n',encoding='utf-8')
    print('Pinned native Auto menu to current portable executable SHA256:',digest)
if __name__=='__main__':main()
