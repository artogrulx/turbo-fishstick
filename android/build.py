#!/usr/bin/env python3
"""Builds the Android app. Usage: build.py OUTPUT.apk [--debug]

The app starts with launcher.html (newest game from the server) and carries a copy of the game for when
there is no internet. Needs a JDK and the Android build tools in $ANDROID_TOOLS (Debian packages unpacked:
dalvik-exchange, apksigner, android.jar) plus Google's aapt2 in its top folder. Signs with ~/.android/debug.keystore.
"""
import glob, os, re, shutil, subprocess, sys, tempfile, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SERVER = 'https://turbo-fishstick-w2a7.onrender.com'
TOOLS = os.environ.get('ANDROID_TOOLS', os.path.expanduser('~/.local/share/ridgeline-android-tools'))
SDK = TOOLS + '/usr/lib/android-sdk'
AAPT2 = TOOLS + '/aapt2'  # Google's self-contained aapt2
ENV = dict(os.environ, LD_LIBRARY_PATH=TOOLS + '/usr/lib/x86_64-linux-gnu/android:' + TOOLS + '/usr/lib/x86_64-linux-gnu')

def run(*command):
    subprocess.run(command, check=True, env=ENV)

def read(path):
    with open(os.path.join(ROOT, path), encoding='utf-8') as f:
        return f.read()

def swap(text, old, new):
    if old not in text:
        sys.exit('build.py: launcher.html no longer contains ' + old)
    return text.replace(old, new, 1)

def align(source, target, extra=()):
    """Copies the zip, adding the extra files, with every stored entry starting on a 4 byte boundary (what zipalign does)."""
    with zipfile.ZipFile(source) as old, open(target, 'wb') as raw, zipfile.ZipFile(raw, 'w') as new:
        entries = [(i.filename, i.compress_type, old.read(i)) for i in old.infolist()]
        entries += [(name, zipfile.ZIP_DEFLATED, data) for name, data in extra]
        for name, method, data in entries:
            info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            info.compress_type = method
            if method == zipfile.ZIP_STORED:
                info.extra = bytes((4 - (raw.tell() + 30 + len(name.encode())) % 4) % 4)
            new.writestr(info, data)

def main():
    out = os.path.abspath(sys.argv[1])
    debug = '--debug' in sys.argv
    game = read('public/game.html').replace('__RIDGELINE_SERVER_URL__', SERVER)
    version = re.search(r"const VERSION='([\d.]+)'", game).group(1)
    major, minor, patch = map(int, version.split('.'))
    # With no internet and nothing saved yet, the app runs the copy inside it.
    launcher = swap(read('launcher.html'), "else{state('fail');say('Could not reach the server. Check your internet connection and try again.');$('retry').hidden=false}",
                    "else{state('done');say('No internet. Starting the copy inside the app…');slow=setTimeout(()=>location.replace('game.html'),1200)}")
    with tempfile.TemporaryDirectory() as work:
        os.makedirs(work + '/assets')
        os.makedirs(work + '/classes')
        for name, text in (('game.html', game), ('index.html', launcher)):
            with open(work + '/assets/' + name, 'w', encoding='utf-8') as f:
                f.write(text)
        android = SDK + '/platforms/android-23/android.jar'
        run(AAPT2, 'compile', '--dir', ROOT + '/android/res', '-o', work + '/res.zip')
        link = [AAPT2, 'link', '-o', work + '/base.apk', '-I', android, '--manifest', ROOT + '/android/AndroidManifest.xml',
                '-A', work + '/assets', '--min-sdk-version', '21', '--target-sdk-version', '29',
                '--version-name', version, '--version-code', str(major * 10000 + minor * 100 + patch), work + '/res.zip']
        run(*link, *(['--debug-mode'] if debug else []))
        run('javac', '-nowarn', '-source', '8', '-target', '8', '-Xlint:-options', '-bootclasspath', android, '-d', work + '/classes',
            *glob.glob(ROOT + '/android/src/**/*.java', recursive=True))
        run('java', '-jar', SDK + '/build-tools/debian/lib/dx.jar', '--dex', '--min-sdk-version=26', '--output=' + work + '/classes.dex', work + '/classes')
        with open(work + '/classes.dex', 'rb') as f:
            align(work + '/base.apk', work + '/aligned.apk', [('classes.dex', f.read())])
        signer = SDK + '/build-tools/debian/apksigner.jar'
        run('java', '-jar', signer, 'sign', '--ks', os.path.expanduser('~/.android/debug.keystore'), '--ks-pass', 'pass:android',
            '--ks-key-alias', 'androiddebugkey', '--out', out, work + '/aligned.apk')
        run('java', '-jar', signer, 'verify', out)
    if os.path.exists(out + '.idsig'):
        os.remove(out + '.idsig')
    print(f'{out}: version {version}, {os.path.getsize(out) // 1024} KB' + (', debuggable' if debug else ''))

main()
