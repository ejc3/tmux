#!/bin/sh

# Features given with tmux -T reach the server, those after the first 32 in
# tty_features (textsize) as well: the client sent only an int, which dropped
# them. They go in a separate message, so a server without it still takes the
# client (checked by hand against older builds: the regress suite has one).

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

exit_status=0
for t in textsize overline overline,textsize; do
	$TMUX kill-server 2>/dev/null
	$OUTER kill-server 2>/dev/null
	$TMUX new -d || exit 1
	$OUTER new -d "unset TMUX; exec $TMUX -T $t attach" || exit 1
	wait_is "$TMUX lsc -F x" x || { echo "-T $t: no client"; exit 1; }
	have=$($TMUX lsc -F '#{client_termfeatures}')
	for f in $(echo $t | tr , ' '); do
		case ",$have," in
		*,$f,*) ;;
		*) echo "-T $t: $f missing from '$have'"; exit_status=1 ;;
		esac
	done
done
exit $exit_status
