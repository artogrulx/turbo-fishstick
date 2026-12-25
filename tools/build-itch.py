#!/usr/bin/env python3
"""Builds the public copy of the browser game, to upload to itch.io.

    python3 tools/build-itch.py OUTPUT_FOLDER

It writes index.html and ridgeline-arena-itch-browser.zip. Compared with the game on our own site it leaves out
what should not be published: the bundled song (it may be someone else's recording), the private group chat,
the name of another company's game, and the link back to the version archive. Online play still uses
the Render server.
"""
import base64
import pathlib
import re
import sys
import zipfile

SERVER = 'https://turbo-fishstick-w2a7.onrender.com'
ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else '_itch')


def swap(text, old, new):
    # Stop the build if the game changed, rather than publish something that should have been removed.
    if text.count(old) != 1:
        raise SystemExit('build-itch: expected exactly one of ' + old)
    return text.replace(old, new)


game = (ROOT / 'public/game.html').read_text(encoding='utf-8')
game = game.replace('__RIDGELINE_SERVER_URL__', SERVER)

# the song
game, songs = re.subn(r'<script type="text/plain" id="rizzSong">[^<]*</script>\n?', '', game)
if songs != 1:
    raise SystemExit('build-itch: the bundled song was not found')
game = swap(game, "[{key:'rizz',title:'Merry Rizzmas',builtin:true,file:true}].concat(", '[].concat(')
game, plays = re.subn(r"if\(t\.file\)\{const raw=atob\(\$\('rizzSong'\)[^\n]*?\}else (?=if\(t\.builtin\))", '', game)
if plays != 1:
    raise SystemExit('build-itch: the song player code was not found')

# the group chat: no address, no button, no sign-in boxes, no Big Screen tab
game = swap(game, "const MESSAGING_DEFAULT='https://messaging-app-cby7.onrender.com';", "const MESSAGING_DEFAULT='';")
game = swap(game, 'function openChat(){', 'function openChat(){return;')
game = swap(game, "['chat','CHAT'],", '')
game, tiles = re.subn(r"mk\('💬','CHAT',[^\n]*?\(\)=>bigTab\('chat'\)\),", '', game)
if tiles != 1:
    raise SystemExit('build-itch: the Big Screen chat tile was not found')
game = game.replace('</style>', '#chatButton,#chatPanel{display:none!important}\n</style>', 1)
game = swap(game, '<h3 class="msgHead">💬 MESSAGING', '<div hidden><h3 class="msgHead">💬 MESSAGING')
game = swap(game, 'role="status">Messaging is off.</div>', 'role="status">Messaging is off.</div></div>')
game = swap(game, 'X/Square or touchpad click chat · ', '')

# the 2D edition sits inside the page as base64; one note in it is meant for developers
start = game.index('>', game.index('id="legacy2d"')) + 1
end = game.index('</script>', start)
flat = base64.b64decode(game[start:end]).decode('utf-8')
flat = swap(flat, 'Deploy your server ZIP to Render. Paste its address to battle players in the same room.',
            'Join the same room as your friends to battle them online.')
game = game[:start] + base64.b64encode(flat.encode('utf-8')).decode('ascii') + game[end:]

# names and links
game = swap(game, 'Same keys as Fortnite. ', '')
game = swap(game, 'Controller (Fortnite layout):', 'Controller:')
game = re.sub('fortnite gamer', 'group', game, flags=re.I)
game = swap(game, '<span><a href="/">GAME WEBSITE / VERSION ARCHIVE</a></span>', '')

for leftover in ('fortnite', 'rizz', 'messaging-app'):
    at = game.lower().find(leftover)
    if at >= 0:
        raise SystemExit('build-itch: still contains %s: %s' % (leftover, game[max(0, at - 80):at + 80]))

OUT.mkdir(parents=True, exist_ok=True)
(OUT / 'index.html').write_text(game, encoding='utf-8')
with zipfile.ZipFile(OUT / 'ridgeline-arena-itch-browser.zip', 'w', zipfile.ZIP_DEFLATED) as z:
    z.write(OUT / 'index.html', 'index.html')
print('build-itch: %d KB, %s' % (len(game.encode()) // 1024, OUT))
