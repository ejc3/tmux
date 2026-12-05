#!/bin/sh

# Kitty images sent by a pane whose output is forwarded (clear-on-attach off).
# Forwarding must leave out every Kitty graphics command, as input_exit_apc
# takes every APC starting with G: one with no keys ("G;...") was forwarded
# raw. And since tmux has the image, the pane is drawn from its
# grid again with it: it was not, and the terminal never got the image.

PATH=/bin:/usr/bin
TERM=screen
export TERM

[ -z "$TEST_TMUX" ] && TEST_TMUX=$(readlink -f ../tmux)
command -v python3 >/dev/null || exit 101

python3 -B - "$TEST_TMUX" <<'PY'
import base64
import sys
from image_test import image_test, kitty
from image_kitty import KittyTerminal

red = (255, 0, 0)
raw = bytes((*red, 255)) * 256

def square(y):
    """Expected pixels for a 16 by 16 image at pixel row y."""
    return {(x, py): red for py in range(y, y + 16) for x in range(16)}

for chunked in (False, True):
    with image_test(sys.argv[1]) as test:
        test.run('set-option', '-s', 'clear-on-attach', 'off')
        client = test.attach(graphical=False, kitty_graphics=True)
        terminal = KittyTerminal()

        # Forwarded output is written as the program wrote it (tmux
        # drawing from its grid would not erase between the two words).
        test.emit(b'\033[3;1Hfor\033[Kwarded\033[4;1H')
        assert b'for\033[Kwarded' in client.data, \
            ('not forwarded', bytes(client.data))

        if not chunked:
            test.emit(kitty('a=T,i=1,f=32,s=16,v=16,C=1', raw))
        else:
            test.emit(kitty('a=T,i=1,f=32,s=16,v=16,C=1,m=1', raw[:512]) +
                b'\033_G;' + base64.b64encode(raw[512:]) + b'\033\\')
        assert b'\033_G;' not in client.data, \
            ('chunk forwarded raw', chunked)
        terminal.feed(client.data)
        terminal.check(square(48))

# A Kitty command with no keys while output is forwarded is left out too.
with image_test(sys.argv[1]) as test:
    test.run('set-option', '-s', 'clear-on-attach', 'off')
    client = test.attach(graphical=False, kitty_graphics=True)
    test.emit(b'for\033[Kwarded\r\n')
    assert b'for\033[Kwarded' in client.data, \
        ('not forwarded', bytes(client.data))
    test.emit(b'\033_G;' + base64.b64encode(raw[:4]) + b'\033\\')
    assert b'\033_G;' not in client.data, ('keyless command forwarded raw',
        bytes(client.data))
PY
