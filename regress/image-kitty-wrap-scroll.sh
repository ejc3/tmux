#!/bin/sh

# A line wrapping from the bottom row leaves the scroll to the terminal's own
# wrap (clear-on-attach off, drawn from the grid with forward-output off).
# With imagescroll the terminal moves its kitty placements then; the image
# stays where the pane has it, after the wrap, after redraws of the rows
# around it and after a full redraw.

PATH=/bin:/usr/bin
TERM=screen
export PATH TERM

[ -z "$TEST_TMUX" ] && TEST_TMUX=$(readlink -f ../tmux)
command -v python3 >/dev/null || exit 101

python3 -B - "$TEST_TMUX" <<'PY'
import sys
from image_test import image_test, kitty
from image_kitty import KittyTerminal

red = (255, 0, 0)

def rectangle(y, h=48):
    """Expected pixels for the visible part of the image."""
    return {(x, py): red for py in range(y, y + h) for x in range(16)}

with image_test(sys.argv[1]) as test:
    test.run('set-option', '-as', 'terminal-features', ',*:imagescroll')
    test.run('set-option', '-s', 'clear-on-attach', 'off')
    test.run('set-option', '-g', 'forward-output', 'off')
    client = test.attach(kitty_graphics=True)
    terminal = KittyTerminal(scroll_images=True)
    test.emit(b'\033[5;1H' + kitty(
        'a=T,i=1,f=32,s=1,v=1,c=2,r=3,C=1', bytes((*red, 255))))
    terminal.feed(client.data)
    terminal.check(rectangle(64))

    # A line wrapping from the bottom row scrolls the image up one row.
    test.emit(b'\033[16;1H' + b'w' * 41)
    terminal.feed(client.data)
    terminal.check(rectangle(48))

    # Redraw each row the image was on and the one it left.
    for row in (4, 5, 6, 7):
        test.emit(b'\033[%d;10Htext' % row)
        terminal.feed(client.data)
        terminal.check(rectangle(48))

    # And a full redraw still has it.
    test.redraw()
    terminal.feed(client.data)
    terminal.check(rectangle(48))
PY
