#!/bin/sh

. ./regress-common.inc

PATH=/bin:/usr/bin
TERM=screen

[ -z "$TEST_TMUX" ] && TEST_TMUX=$(readlink -f ../tmux)
TMUX="$TEST_TMUX -LtestA$$ -f/dev/null"
$TMUX kill-server 2>/dev/null

TMP=$(mktemp)
trap "rm -f $TMP" 0 1 15

$TMUX -f/dev/null new -d -x10 -y3 "printf 'abcdef\n\033]2;ready\007'; cat" || exit 1
wait_for_output ready $TMUX display -p '#{pane_title}' || exit 1
$TMUX set -g window-size manual || exit 1

# Wait for the program's output to be read: the cursor at 0,1.
n=0
until [ "$($TMUX display -p '#{cursor_x},#{cursor_y}')" = 0,1 ]; do
	n=$((n + 1))
	[ $n -gt 400 ] && { echo "output not read"; exit 1; }
	sleep 0.05
done

$TMUX display -pF '#{cursor_x} #{cursor_y} #{cursor_character}' >>$TMP
$TMUX capturep -p|awk '{print NR-1,$0}' >>$TMP
$TMUX resizew -x20 || exit 1
$TMUX display -pF '#{cursor_x} #{cursor_y} #{cursor_character}' >>$TMP
$TMUX capturep -p|awk '{print NR-1,$0}' >>$TMP
$TMUX resizew -x3 || exit 1
$TMUX display -pF '#{cursor_x} #{cursor_y} #{cursor_character}' >>$TMP
$TMUX capturep -p|awk '{print NR-1,$0}' >>$TMP
$TMUX resizew -x10 || exit 1
$TMUX display -pF '#{cursor_x} #{cursor_y} #{cursor_character}' >>$TMP
$TMUX capturep -p|awk '{print NR-1,$0}' >>$TMP

cmp -s $TMP cursor-test4.result || exit 1

$TMUX kill-server 2>/dev/null
exit 0
