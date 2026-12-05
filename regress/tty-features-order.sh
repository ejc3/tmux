#!/bin/sh

# tmux -T sends the features named as a mask of their places in
# tty_features[], so a client and a server of different builds agree only if
# every feature keeps its place: upstream's come first in upstream's order,
# and features added since go after them. The mask is 64 bits in tmux; tmux
# -T sends the first 32 as an int, as every server takes, and all 64 in a
# separate message when a later one is given (terminal-features-T.sh).

PATH=/bin:/usr/bin

UPSTREAM='256 appesc bpaste ccolour clipboard cstyle ecmasgr extkeys focus
hyperlinks ignorefkeys imagescroll kittygraphics margins mouse osc7 overline
programstatus pointer progressbar rectfill rgb sixel strikethrough sync title
usstyle utf8'

SRC=$(dirname "$0")/../tty-features.c
[ -f "$SRC" ] || { echo "no $SRC"; exit 1; }
ALL=$(awk '/tty_features\[\] = \{/,/^\};/' "$SRC" |
    grep -o 'tty_feature_[a-z0-9]*' | sed 's/tty_feature_//')

exit_status=0
want=$(echo $UPSTREAM)
have=$(echo $ALL | cut -d' ' -f1-$(echo $UPSTREAM | wc -w))
if [ "$have" != "$want" ]; then
	echo "FAIL: upstream's features moved: '$have', not '$want'"
	exit_status=1
fi
n=$(echo $ALL | wc -w)
if [ "$n" -gt 64 ]; then
	echo "FAIL: $n features do not fit the mask (TTY_FEATURE_BIT)"
	exit_status=1
fi
exit $exit_status
