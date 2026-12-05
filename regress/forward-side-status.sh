#!/bin/sh

# A side status line takes columns of the terminal, so a pane as wide as the
# terminal (a window sized by hand) is not forwarded: tmux draws the pane
# beside the side status. It was forwarded: the output went across the side
# status and wrapped at the terminal's width, not the pane's.

PATH=/bin:/usr/bin
TERM=screen
LC_ALL=C.UTF-8
export PATH TERM LC_ALL

[ -z "$TEST_TMUX" ] && TEST_TMUX=$(readlink -f ../tmux)
TMUX="$TEST_TMUX -Ltest$$ -f/dev/null"
OUTER="$TEST_TMUX -Ltest$$o -f/dev/null"
trap '$TMUX kill-server 2>/dev/null; $OUTER kill-server 2>/dev/null' 0 1 15

wait_is() {
	n=0
	while [ "$(eval "$1")" != "$2" ]; do
		n=$((n + 1))
		[ $n -gt 400 ] && return 1
		sleep 0.01
	done
}

for side in left right; do
	$TMUX kill-server 2>/dev/null
	$OUTER kill-server 2>/dev/null
	$TMUX new -d -x 30 -y 4 \
	    "stty -echo; read x; printf '%030d\\033]7;done\\007' 0; exec cat" \; \
	    set -g status off \; set -s clear-on-attach off \; \
	    set -g window-size manual \; set -g side-status $side \; \
	    set -g side-status-width 6 \; set -g side-status-format SIDE ||
		exit 1
	$TMUX resize-window -x 30 -y 4 || exit 1
	$OUTER new -d -x 30 -y 4 "unset TMUX; exec $TMUX attach" \; \
	    set -g status off || exit 1
	wait_is "$OUTER capturep -p | grep -c SIDE" 1 ||
		{ echo "$side: no side status"; exit 1; }
	$TMUX send -l x \; send Enter
	wait_is "$TMUX display -p '#{pane_path}'" done || exit 1
	$TMUX display -p x >/dev/null
	if ! wait_is "$OUTER capturep -p | sed -n 2p | grep -c 0" 0 ||
	    ! wait_is "$OUTER capturep -p | grep -c SIDE" 1; then
		echo "$side: forwarded over the side status:"
		$OUTER capturep -p
		exit 1
	fi
done
exit 0
