#!/bin/sh

# Contracts no runtime test can reach, checked in the source.
#
# tty_block_start ends a grace period: the timer it arms must end the block.
# With TTY_GRACE left set, the timer took the grace branch, which does not end
# a block, and the client stayed blocked for good. It needs the queue to pass
# the hard limit within the 10 ms grace period, which a test cannot arrange.
#
# grid_trim_overhang drops cells that may hold extended cells: the line must
# be marked for compaction, or their entries are never reclaimed. Only the
# memory held shows it.

PATH=/bin:/usr/bin

DIR=$(dirname "$0")/..
exit_status=0

body() {
	[ -f "$DIR/$1" ] || { echo "no $DIR/$1"; exit 1; }
	b=$(awk "/^$2\\(/,/^}/" "$DIR/$1")
	[ -n "$b" ] || { echo "no $2 in $1"; exit 1; }
	echo "$b"
}

body tty.c tty_block_start | grep -q '~TTY_GRACE' || {
	echo "FAIL: tty_block_start does not clear TTY_GRACE"
	exit_status=1
}
body grid.c grid_trim_overhang | grep -q 'GRID_LINE_NEEDS_COMPACT' || {
	echo "FAIL: grid_trim_overhang does not mark the line for compaction"
	exit_status=1
}
exit $exit_status
