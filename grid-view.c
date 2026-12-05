/* $OpenBSD: grid-view.c,v 1.42 2026/11/26 12:35:47 nicm Exp $ */

/*
 * Copyright (c) 2008 Nicholas Marriott <nicholas.marriott@gmail.com>
 *
 * Permission to use, copy, modify, and distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF MIND, USE, DATA OR PROFITS, WHETHER
 * IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING
 * OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */

#include <sys/types.h>

#include <string.h>

#include "tmux.h"

/*
 * Grid view functions. These work using coordinates relative to the visible
 * screen area.
 */

#define grid_view_x(gd, x) (x)
#define grid_view_y(gd, y) ((gd)->hsize + (y))

/* Get cell. */
void
grid_view_get_cell(struct grid *gd, u_int px, u_int py, struct grid_cell *gc)
{
	grid_get_cell(gd, grid_view_x(gd, px), grid_view_y(gd, py), gc);
}

/*
 * Get the character a cell is part of: the cell itself, or the character
 * before it if it is padding (however wide: a tab can be wider than any
 * other character). Returns its x, or 0 for padding without one.
 */
u_int
grid_view_get_char(struct grid *gd, u_int px, u_int py, struct grid_cell *gc)
{
	u_int	x = px;

	grid_view_get_cell(gd, x, py, gc);
	while ((gc->flags & GRID_FLAG_PADDING) && x != 0)
		grid_view_get_cell(gd, --x, py, gc);
	return (x);
}

/*
 * The cells of the character at px: its first cell in *start and one past
 * its last in *end. This is the rule for characters everywhere: a character
 * is one to UTF8_MAXWIDTH cells, its first cell and padding after it.
 */
void
grid_view_get_extent(struct grid *gd, u_int px, u_int py, u_int *start,
    u_int *end)
{
	struct grid_cell	gc;
	u_int			x;

	*start = grid_view_get_char(gd, px, py, &gc);
	for (x = px + 1; x < gd->sx; x++) {
		grid_view_get_cell(gd, x, py, &gc);
		if (~gc.flags & GRID_FLAG_PADDING)
			break;
	}
	*end = x;
}

/*
 * Whether an edit starting or ending at px splits a character. A tab is not
 * one: the terminal has only the blank cells it moved over, and so has tmux
 * after an edit inside it.
 */
int
grid_view_splits(struct grid *gd, u_int px, u_int py)
{
	struct grid_cell	gc;

	if (px == 0 || px >= gd->sx)
		return (0);
	grid_view_get_cell(gd, px, py, &gc);
	if (~gc.flags & GRID_FLAG_PADDING)
		return (0);
	grid_view_get_char(gd, px, py, &gc);
	return ((~gc.flags & GRID_FLAG_TAB) != 0);
}

/*
 * An edit starts or ends at px: if that splits a character, clear all of it,
 * as terminals do, so no character is left without some of its cells.
 * Returns 1 if a character was cleared.
 */
static int
grid_view_break(struct grid *gd, u_int px, u_int py, u_int bg)
{
	u_int	start, end;

	if (!grid_view_splits(gd, px, py))
		return (0);
	grid_view_get_extent(gd, px, py, &start, &end);
	grid_clear(gd, grid_view_x(gd, start), grid_view_y(gd, py),
	    end - start, 1, bg);
	return (1);
}

/* Set cell. */
void
grid_view_set_cell(struct grid *gd, u_int px, u_int py,
    const struct grid_cell *gc)
{
	grid_set_cell(gd, grid_view_x(gd, px), grid_view_y(gd, py), gc);
	grid_trim_overhang(gd, grid_view_y(gd, py));
}

/* Set padding. */
void
grid_view_set_padding(struct grid *gd, u_int px, u_int py, int bg)
{
	grid_set_padding(gd, grid_view_x(gd, px), grid_view_y(gd, py), bg);
	grid_trim_overhang(gd, grid_view_y(gd, py));
}

/* Set cells. */
int
grid_view_set_cells(struct grid *gd, u_int *px, u_int py,
    const struct grid_cell *gc, const char *s, u_int *nx, int check)
{
	int	changed;

	changed = grid_set_cells(gd, px, grid_view_y(gd, py), gc, s, nx, check);
	grid_trim_overhang(gd, grid_view_y(gd, py));
	return (changed);
}

/* Clear into history, returning how many lines went there. */
u_int
grid_view_clear_history(struct grid *gd, u_int bg)
{
	struct grid_line	*gl;
	u_int			 yy, last;

	/* Find the last used line. */
	last = 0;
	for (yy = 0; yy < gd->sy; yy++) {
		gl = grid_get_line(gd, grid_view_y(gd, yy));
		if (gl->cellused != 0)
			last = yy + 1;
#ifdef ENABLE_IMAGES
		else if (image_grid_line_has_images(gl))
			last = yy + 1;
#endif
	}
	if (last == 0) {
		grid_view_clear(gd, 0, 0, gd->sx, gd->sy, bg);
		return (0);
	}

	/* Scroll the lines into the history. */
	for (yy = 0; yy < last; yy++) {
		grid_collect_history(gd, 0);
		grid_scroll_history(gd, bg);
	}
	if (last < gd->sy)
		grid_view_clear(gd, 0, 0, gd->sx, gd->sy - last, bg);
	gd->hscrolled = 0;
	return (last);
}

/* Clear area, and all of any character it splits. */
int
grid_view_clear(struct grid *gd, u_int px, u_int py, u_int nx, u_int ny,
    u_int bg)
{
	u_int	yy;
	int	broken = 0;

	for (yy = py; yy < py + ny; yy++) {
		broken |= grid_view_break(gd, px, yy, bg);
		if (nx < gd->sx - px)
			broken |= grid_view_break(gd, px + nx, yy, bg);
	}

	grid_clear(gd, grid_view_x(gd, px), grid_view_y(gd, py), nx, ny, bg);
	for (yy = py; yy < py + ny; yy++)
		grid_trim_overhang(gd, grid_view_y(gd, yy));
	return (broken);
}

/* Discard a line and its image spans. */
static void
grid_view_discard_line(struct grid *gd, u_int py, u_int bg)
{
	grid_free_lines(gd, py, 1);
	grid_empty_line(gd, py, bg);
	if (py != 0)
		gd->linedata[py - 1].flags &= ~GRID_LINE_WRAPPED;
}

/* Scroll region up. */
void
grid_view_scroll_region_up(struct grid *gd, u_int rupper, u_int rlower,
    u_int bg)
{
#ifdef ENABLE_IMAGES
	struct image_saved	*saved;
#endif
	u_int			 n = rlower - rupper;

	if (gd->flags & GRID_HISTORY) {
		grid_collect_history(gd, 0);
		if (rupper == 0 && rlower == gd->sy - 1) {
			grid_scroll_history(gd, bg);
			grid_add_push(gd, GRID_PUSH_SCROLL, 0, 0, 1);
		}
		else {
			grid_add_push(gd, GRID_PUSH_REGION, rupper, rlower, 1);
			rupper = grid_view_y(gd, rupper);
			rlower = grid_view_y(gd, rlower);
#ifdef ENABLE_IMAGES
			saved = image_grid_save_lines(gd, rupper, rupper + 1, n, 1);
#endif
			grid_scroll_history_region(gd, rupper, rlower, bg);
#ifdef ENABLE_IMAGES
			image_grid_restore_lines(gd, saved);
#endif
		}
	} else {
		rupper = grid_view_y(gd, rupper);
		if (n == 0) {
			grid_view_discard_line(gd, rupper, bg);
			return;
		}
#ifdef ENABLE_IMAGES
		saved = image_grid_save_lines(gd, rupper, rupper + 1, n, 1);
#endif
		grid_move_lines(gd, rupper, rupper + 1, n, bg);
#ifdef ENABLE_IMAGES
		image_grid_restore_lines(gd, saved);
#endif
	}
}

/* Scroll region down. */
void
grid_view_scroll_region_down(struct grid *gd, u_int rupper, u_int rlower,
    u_int bg)
{
#ifdef ENABLE_IMAGES
	struct image_saved	*saved;
#endif
	u_int			 n = rlower - rupper;

	rupper = grid_view_y(gd, rupper);
	if (n == 0) {
		grid_view_discard_line(gd, rupper, bg);
		return;
	}
#ifdef ENABLE_IMAGES
	saved = image_grid_save_lines(gd, rupper + 1, rupper, n, 1);
#endif
	grid_move_lines(gd, rupper + 1, rupper, n, bg);
#ifdef ENABLE_IMAGES
	image_grid_restore_lines(gd, saved);
#endif
}

/* Insert lines. */
void
grid_view_insert_lines(struct grid *gd, u_int py, u_int ny, u_int bg)
{
#ifdef ENABLE_IMAGES
	struct image_saved	*saved;
#endif
	u_int			 sy;

	py = grid_view_y(gd, py);

	sy = grid_view_y(gd, gd->sy);

#ifdef ENABLE_IMAGES
	saved = image_grid_save_lines(gd, py + ny, py, sy - py - ny, 0);
#endif
	grid_move_lines(gd, py + ny, py, sy - py - ny, bg);
#ifdef ENABLE_IMAGES
	image_grid_restore_lines(gd, saved);
#endif
}

/* Insert lines in region. */
void
grid_view_insert_lines_region(struct grid *gd, u_int rlower, u_int py,
    u_int ny, u_int bg)
{
#ifdef ENABLE_IMAGES
	struct image_saved	*saved;
#endif
	u_int			 ny2;

	rlower = grid_view_y(gd, rlower);

	py = grid_view_y(gd, py);

	ny2 = rlower + 1 - py - ny;
#ifdef ENABLE_IMAGES
	saved = image_grid_save_lines(gd, rlower + 1 - ny2, py, ny2, 0);
#endif
	grid_move_lines(gd, rlower + 1 - ny2, py, ny2, bg);
#ifdef ENABLE_IMAGES
	image_grid_restore_lines(gd, saved);
#endif
	grid_clear(gd, 0, py + ny2, gd->sx, ny - ny2, bg);
}

/* Delete lines. */
void
grid_view_delete_lines(struct grid *gd, u_int py, u_int ny, u_int bg)
{
#ifdef ENABLE_IMAGES
	struct image_saved	*saved;
#endif
	u_int			 sy;

	py = grid_view_y(gd, py);

	sy = grid_view_y(gd, gd->sy);

#ifdef ENABLE_IMAGES
	saved = image_grid_save_lines(gd, py, py + ny, sy - py - ny, 0);
#endif
	grid_move_lines(gd, py, py + ny, sy - py - ny, bg);
#ifdef ENABLE_IMAGES
	image_grid_restore_lines(gd, saved);
#endif
	grid_clear(gd, 0, sy - ny, gd->sx, ny, bg);
}

/* Delete lines inside scroll region. */
void
grid_view_delete_lines_region(struct grid *gd, u_int rlower, u_int py,
    u_int ny, u_int bg)
{
#ifdef ENABLE_IMAGES
	struct image_saved	*saved;
#endif
	u_int			 ny2;

	rlower = grid_view_y(gd, rlower);

	py = grid_view_y(gd, py);

	ny2 = rlower + 1 - py - ny;
#ifdef ENABLE_IMAGES
	saved = image_grid_save_lines(gd, py, py + ny, ny2, 0);
#endif
	grid_move_lines(gd, py, py + ny, ny2, bg);
#ifdef ENABLE_IMAGES
	image_grid_restore_lines(gd, saved);
#endif
	grid_clear(gd, 0, py + ny2, gd->sx, ny - ny2, bg);
}

/*
 * Insert characters, clearing all of any character split where they go in or
 * where cells move off the end of the line. Returns 1 if a character was.
 */
int
grid_view_insert_cells(struct grid *gd, u_int px, u_int py, u_int nx, u_int bg)
{
	u_int	sx = gd->sx;
	int	broken;

	if (px >= sx)
		return (0);
	if (nx >= sx - px)
		return (grid_view_clear(gd, px, py, sx - px, 1, bg));

	broken = grid_view_break(gd, px, py, bg);
	broken |= grid_view_break(gd, sx - nx, py, bg);
	grid_move_cells(gd, grid_view_x(gd, px + nx), grid_view_x(gd, px),
	    grid_view_y(gd, py), sx - px - nx, bg);
	grid_clear(gd, grid_view_x(gd, px), grid_view_y(gd, py), nx, 1, bg);
	grid_trim_overhang(gd, grid_view_y(gd, py));
	return (broken);
}

/*
 * Delete characters, clearing all of any character split where they start or
 * end. Returns 1 if a character was.
 */
int
grid_view_delete_cells(struct grid *gd, u_int px, u_int py, u_int nx, u_int bg)
{
	u_int	sx = gd->sx;
	int	broken;

	if (px >= sx)
		return (0);
	if (nx >= sx - px)
		return (grid_view_clear(gd, px, py, sx - px, 1, bg));

	broken = grid_view_break(gd, px, py, bg);
	broken |= grid_view_break(gd, px + nx, py, bg);
	grid_move_cells(gd, grid_view_x(gd, px), grid_view_x(gd, px + nx),
	    grid_view_y(gd, py), sx - px - nx, bg);
	grid_clear(gd, grid_view_x(gd, sx - nx), grid_view_y(gd, py), nx, 1,
	    bg);
	grid_trim_overhang(gd, grid_view_y(gd, py));
	return (broken);
}

/* Convert cells into a string. */
char *
grid_view_string_cells(struct grid *gd, u_int px, u_int py, u_int nx)
{
	px = grid_view_x(gd, px);
	py = grid_view_y(gd, py);

	return (grid_string_cells(gd, px, py, nx, NULL, 0, NULL));
}
