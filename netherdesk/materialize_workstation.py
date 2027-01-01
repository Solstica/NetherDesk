"""Materialize the exact approved upstream and the platform-specific overlays."""
from pathlib import Path
import argparse
import subprocess
import sys

HERE = Path(__file__).resolve().parent
PACKAGE = 'cn.crossdesk.mobile.netherdeskworkgame'
WINDOWS = ['--keyboard-redirection', '--wan-office', '--service-hardening',
           '--low-bandwidth-office', '--padding-trace', '--input-recovery', '--private-turn']

def run(*args):
    subprocess.run([str(arg) for arg in args], check=True)
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('dest', type=Path)
    parser.add_argument('--platform', required=True, choices=['android','windows'])
    parser.add_argument('--upstream-cache', type=Path)
    args = parser.parse_args()
    dest = args.dest.resolve()
    flags = WINDOWS if args.platform == 'windows' else ['--keyboard-redirection']
    if args.upstream_cache:
        flags = [*flags, '--upstream-cache', str(args.upstream_cache.resolve())]
    run(sys.executable, HERE/'bootstrap.py', dest, *flags)
    # Game patch includes the independently tested Android identity; the unified
    # APK has its own side-by-side package, never overwrites either older APK.
    for patch in ['game-touch.patch','file-drop.patch']:
        run('git','-C',dest,'apply','--check',HERE/patch)
        run('git','-C',dest,'apply','--index',HERE/patch)
    gradle = dest/'apps/android/app/build.gradle'
    text = gradle.read_text(encoding='utf-8')
    old = "applicationIdSuffix '.netherdeskgametouch'"
    if text.count(old) != 1: raise ValueError('Unexpected game package baseline')
    gradle.write_text(text.replace(old, "applicationIdSuffix '.netherdeskworkgame'"),encoding='utf-8')
    run('git','-C',dest,'add','apps/android/app/build.gradle')
if __name__ == '__main__': main()
