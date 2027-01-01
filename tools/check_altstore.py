#!/usr/bin/env python3
"""Checks altstore/source.json against the iPhone app it offers: python3 tools/check_altstore.py FILE.ipa
AltStore refuses an app whose version, permissions or name differ from the source. Add each release at the top of "versions"."""
import json, os, plistlib, subprocess, sys, tempfile, zipfile
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
app = json.load(open(os.path.join(here, 'altstore', 'source.json'), encoding='utf-8'))['apps'][0]
new, ipa = app['versions'][0], sys.argv[1]
bad = []
def same(what, a, b):
    if a != b: bad.append(f'{what}: source {a!r}, app {b!r}')
with zipfile.ZipFile(ipa) as z, tempfile.TemporaryDirectory() as t:
    info = plistlib.loads(z.read('Payload/BeepWatch.app/Info.plist'))
    z.extractall(t)
    out = subprocess.run(['codesign', '-d', '--entitlements', '-', '--xml', os.path.join(t, 'Payload/BeepWatch.app')], capture_output=True).stdout
same('bundle', app['bundleIdentifier'], info['CFBundleIdentifier'])
same('version', new['version'], info['CFBundleShortVersionString'])
same('build', new['buildVersion'], info['CFBundleVersion'])
same('iOS', new['minOSVersion'], info['MinimumOSVersion'])
same('size', new['size'], os.path.getsize(ipa))
same('file name', os.path.basename(new['downloadURL']), os.path.basename(ipa))
same('entitlements', sorted(app['appPermissions']['entitlements']), sorted(plistlib.loads(out)) if out.strip() else [])
same('privacy', app['appPermissions']['privacy'], {k: v for k, v in info.items() if k.endswith('UsageDescription')})
for v in app['versions'][1:]: same('an older version with the same number', (v['version'], v['buildVersion']) == (new['version'], new['buildVersion']), False)
base = 'https://raw.githubusercontent.com/DrRetroMod/Beep-and-Watch/main/'
for u in [app['iconURL']] + [s['imageURL'] for s in app['screenshots']]:
    if not (u.startswith(base) and os.path.exists(os.path.join(here, u[len(base):]))): bad.append('no such picture: ' + u)
print('\n'.join(bad) or 'AltStore source ok: ' + new['version'])
sys.exit(bool(bad))
