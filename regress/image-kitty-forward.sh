#!/bin/sh

# A kitty image sent by a pane whose output is forwarded (clear-on-attach
# off): forwarding leaves the command out, since tmux has the image, so the
# pane must be drawn from its grid again with the image. It was not: the
# command was answered and the terminal never got the image.

PATH=/bin:/usr/bin
TERM=screen
export TERM

[ -z "$TEST_TMUX" ] && TEST_TMUX=$(readlink -f ../tmux)
command -v python3 >/dev/null || exit 101

python3 -B - "$TEST_TMUX" <<'PY'
import sys
from image_test import image_test, kitty

raw = bytes((255, 0, 0, 255)) * 256
with image_test(sys.argv[1]) as test:
    test.run('set-option', '-s', 'clear-on-attach', 'off')
    client = test.attach(graphical=False, kitty_graphics=True)

    # Forwarded output is written as the program wrote it (tmux drawing
    # from its grid would not erase between the two words).
    test.emit(b'for\033[Kwarded\r\n')
    assert b'for\033[Kwarded' in client.data, \
        ('not forwarded', bytes(client.data))

    test.emit(kitty('a=T,i=1,f=32,s=16,v=16,C=1,q=2', raw))
    client.read(0.5)
    assert b'\033_G' in client.data, ('no image drawn', bytes(client.data))
PY
