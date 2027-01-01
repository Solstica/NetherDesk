import argparse
import hashlib
import json
from pathlib import Path
import shutil
import zipfile
from package_dev import provenance, json_bytes

PACKAGE = 'cn.crossdesk.mobile.netherdeskgametouch'
NAME = 'NetherDesk-android-arm64-game-touch-test.apk'
def info(source):
    meta = provenance(source, 'android')
    meta.update(rebuild='python netherdesk/bootstrap.py source --game-touch',
                application_id=PACKAGE,
                purpose='Side-by-side game touch mode and keyboard redirection experiment; independent pairing identity; not an app upgrade')
    return meta
def main():
    p=argparse.ArgumentParser();p.add_argument('phase',choices=['prepare','collect'])
    p.add_argument('--source',type=Path,required=True)
    p.add_argument('--output',type=Path)
    a=p.parse_args();meta=info(a.source)
    if a.phase=='prepare':
        out=a.source/'apps/android/app/src/main/assets'
        out.mkdir(parents=True,exist_ok=True)
        (out/'NETHERDESK-SOURCE.json').write_bytes(json_bytes(meta))
        return
    if a.output is None:p.error('--output required for collect')
    apk=a.source/'apps/android/app/build/outputs/apk/debug/app-debug.apk'
    # The CI verifier already checks the signed APK ABI, alignment and package ID.
    # Do not rewrite/modify signed APK contents.
    with zipfile.ZipFile(apk) as z:
        assert json.loads(z.read('assets/NETHERDESK-SOURCE.json'))==meta
        assert 'lib/arm64-v8a/libcrossdesk_android.so' in z.namelist()
        assert 'assets/THIRD_PARTY_NOTICES.txt' in z.namelist()
    a.output.mkdir(exist_ok=False)
    out=a.output/NAME;shutil.copy2(apk,out)
    (a.output/'NETHERDESK-SOURCE.json').write_bytes(json_bytes(meta))
    shutil.copy2(Path(__file__).with_name('KEYBOARD_REDIRECTION.md'),a.output/'KEYBOARD_REDIRECTION.md')
    shutil.copy2(Path(__file__).with_name('GAME_TOUCH.md'),a.output/'GAME_TOUCH.md')
    digest=hashlib.sha256(out.read_bytes()).hexdigest()
    (a.output/'SHA256SUMS.txt').write_text(f'{digest}  {out.name}\n',encoding='ascii')
    print(f'{out.name}: {out.stat().st_size} bytes SHA256 {digest}')
if __name__=='__main__':main()
