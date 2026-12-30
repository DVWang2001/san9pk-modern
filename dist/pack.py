"""python dist/pack.py VERSION : build.bat first, then this makes san9pk-modern-VERSION.zip in the repo root"""
import os, subprocess, sys, zipfile
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); v = sys.argv[1]
fsr = open(f'{R}/src/fsr/ffx_fsr1.h', encoding='utf-8').read()
i = fsr.index('Copyright'); notice = fsr[i:fsr.index('THE SOFTWARE.', i) + 13]
notice = '\n'.join(l.lstrip('/ ').rstrip() for l in notice.splitlines())
lic = open(f'{R}/LICENSE', encoding='utf-8').read() + '\n\n---- AMD FidelityFX Super Resolution 1.0 ----\n\n' + notice + '\n'
dll = open(f'{R}/MyDoc.dll', 'rb').read()
deps = [l.split()[-1] for l in subprocess.run(['C:/MinGW/bin/objdump.exe', '-p', f'{R}/MyDoc.dll'], capture_output=True, text=True, check=True).stdout.splitlines() if 'DLL Name' in l]
assert deps and not any('gcc' in d.lower() for d in deps), f'players do not have these: {deps}'
with zipfile.ZipFile(f'{R}/san9pk-modern-{v}.zip', 'w', zipfile.ZIP_DEFLATED) as z:
    z.writestr('patch/MyDoc.dll', dll)
    z.write(f'{R}/dist/setup.ps1', 'patch/setup.ps1')
    for f in ('install.bat', 'uninstall.bat', 'README.txt'): z.write(f'{R}/dist/{f}', f)
    z.writestr('LICENSE.txt', lic.replace('\r', '').replace('\n', '\r\n'))
