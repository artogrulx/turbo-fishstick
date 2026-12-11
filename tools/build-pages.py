#!/usr/bin/env python3
"""Builds the website as plain files for GitHub Pages. Multiplayer still runs on the Render server."""
import json
import pathlib
import sys

SERVER = 'https://turbo-fishstick-w2a7.onrender.com'
ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else '_site')


def read(name):
    return (ROOT / name).read_text(encoding='utf-8')


def write(name, text):
    path = OUT / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding='utf-8')


def swap(text, old, new):
    # Stop the build if the website changed and a link would be left pointing at the Node server.
    if old not in text:
        raise SystemExit('build-pages: expected to find ' + old)
    return text.replace(old, new)


def game(name, back):
    return read(name).replace('__RIDGELINE_SERVER_URL__', SERVER).replace('href="/"', 'href="%s"' % back)


index = read('public/index.html')
index = swap(index, 'href="/play"', 'href="play.html"')
index = swap(index, 'href="/download"', 'href="ridgeline-arena.html" download')
index = swap(index, "fetch('/api/stats'", "fetch('%s/api/stats'" % SERVER)
write('index.html', index)

write('play.html', game('public/game.html', './'))
write('ridgeline-arena.html', game('public/game.html', SERVER + '/'))
write('launcher.html', read('launcher.html'))
