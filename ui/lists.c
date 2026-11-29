/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * lists.c - the window's two lists.
 *
 * Above, the repositories followed: what each has, the latest release
 * GitHub had at the last check, and whether it is current; rows are
 * selected for Update and the rest (a click, Shift+click for more, ^A).
 * Below, what Find found: repositories (a tick by those followed), or
 * owners, whose repositories a double click lists; Backspace goes back
 * to the owners.
 */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "ui.h"
#include "colours.h"
#include "util.h"
#include "clip.h"
#include "text.h"

/* ---------------- the repositories followed ---------------- */

static long cursor;			/* the row the keys move from */

int found_new_count(void)
{
	short i, n = 0;
	for (i = 0; i < nrepos; i++)
		if (repos[i]->latest[0] && !repo_current(repos[i]))
			n++;
	return n;
}

long repos_selected(void)
{
	short i, n = 0;
	for (i = 0; i < nrepos; i++)
		n += repos[i]->sel;
	return n;
}

/* a row's state, and its colour */
static const char *state_of(const REPO *r, short *p)
{
	*p = P_DIM;
	if (!r->latest[0]) {
		if (!r->note[0])
			return "Not checked";
		if (!strncmp(r->note, "it has no release", 17))
			return "No release";
		*p = P_ERR;
		return "Failed";
	}
	if (r->note[0]) {
		*p = P_ERR;
		return "Failed";
	}
	if (!r->have[0]) {
		*p = P_NEW;
		return "Not downloaded";
	}
	if (repo_current(r)) {
		*p = P_OK;
		return "Current";
	}
	*p = P_NEW;
	return "New release";
}

/* the columns, in characters: name, have, latest, state; the folder
   takes the rest when there is room */
#define C_HAVE   12
#define C_LATEST 12
#define C_STATE  15
static short col_name(short cols)
{
	short n = cols - C_HAVE - C_LATEST - C_STATE - 2;
	if (cols >= 90)
		n = 30;
	return n < 12 ? 12 : n;
}

static void column_titles(WIN *w, const char *const *t, const short *x, short n)
{
	short i, y = w->work.y;
	GRECT r = w->work;
	r.h = w->head_h;
	fill(&r, 0);
	/* bold dim, as EFTP's (D41). Bold made by drawing the words again a
	   pixel to the right: the VDI's bold effect took a stock Falcon 55 to
	   95 ms more for the window's two rows of titles (EmuTOS draws it a
	   glyph at a time), this a few */
	for (i = 0; i < n; i++) {
		short tx = w->work.x + x[i] * cw, k = (short)strlen(t[i]);
		if (!colour) {
			/* black on the white just filled: draw.c's plain text and its
			   bold (text_fx), straight into TOS's screen on an ST (the two
			   VDI runs took an 8 MHz ST 45 ms for Find's four titles) */
			text_at(tx, y, t[i], k, k, TX_LTR | TX_ON_WHITE | TX_BOLD);
			continue;
		}
		text_pen_at(pen[P_DIM], tx, y, t[i], k, k, TX_LTR);
		if (!(cw & 7))
			tx = (tx + 3) & ~7;	/* where text_pen_at put it */
		text_n(vdi_h, tx + 1, y, t[i], k);
	}
	line_col(w->work.x, y + w->head_h - 1, w->work.x + w->work.w - 1, y + w->head_h - 1, pen[P_LINE]);
}

/* one cell: text cut to its column, in a colour or inverted on the bar */
static void cell(short x, short y, const char *s, short width, short p, short sel, short flags)
{
	if (!sel)
		flags |= TX_ON_WHITE;
	/* never bold or light in a row, not even without colours: either
	   costs a stock Falcon 4 times plain text (the guidelines' Speed) */
	if (sel || !colour || p == P_TEXT)
		text_at(x, y, s, (long)strlen(s), width, flags | (sel ? TX_INVERSE : 0));
	else
		text_pen_at(pen[p], x, y, s, (long)strlen(s), width, flags);
}

/* a selected row in black and white on a 68000: drawn plain on white
   (text_plain, straight into TOS's screen), then inverted by the CPU
   (common's scr_xor), the same pixels as white text on the black bar by
   the VDI's transparent text, which cost an 8 MHz ST some 30 ms a row */
static int bar_by_xor(short sel)
{
	return sel && !colour && scr_cpu_wins();
}

static void row_xor(const GRECT *r)
{
	short p[4];
	p[0] = r->x;
	p[1] = r->y;
	p[2] = r->x + r->w - 1;
	p[3] = r->y + r->h - 1;
	scr_xor(vdi_h, p);
}

/* a row of plain cells in black and white on a 68000, as one line of
   text: each cell's words at its column, spaces between, drawn with one
   text_plain in place of five text_at calls (an 8 MHz ST some 8 ms a row
   that way, this some 4). 0 when
   it can't be (colour, a font not on a byte, a letter past ASCII: Hebrew
   and the rest go through text_at's bidi and font maps) */
#define ROWMAX 160
static char row_line[ROWMAX + 1];
static short row_len;

static int row_begin(short cols)
{
	if (colour || !scr_cpu_wins() || (cw & 7) || cols <= 0)
		return 0;
	row_len = cols > ROWMAX ? ROWMAX : cols;
	memset(row_line, ' ', row_len);
	return 1;
}

static int row_cell(short col, const char *s, short width)
{
	short i;
	for (i = 0; s[i] && i < width && col + i < row_len; i++) {
		if ((unsigned char)s[i] >= 0x80 || (unsigned char)s[i] < 0x20)
			return 0;
		row_line[col + i] = s[i];
	}
	return 1;
}

/* a row cut off by the pane's bottom with fewer than 3 pixels showing
   gets no text: nobody reads a letter's top two lines, and text cut by
   the clip is EmuTOS's slow way (10-25 ms a scroll on a stock Falcon) */
static int sliver(WIN *w, short y)
{
	return w->work.y + w->work.h - y < 3;
}

/* the rows a redraw's rectangle touches, first to end: only they are
   drawn (the guidelines' Speed: a row changed is a row drawn) */
static void rows_in(WIN *w, GRECT *clip, long *first, long *end)
{
	short y0 = clip->y - w->work.y - w->head_h, y1 = y0 + clip->h;
	long last = w->top + win_rows(w) + 1;
	*first = w->top + (y0 > 0 ? y0 / ch : 0);
	*end = y1 > 0 ? w->top + (y1 + ch - 1) / ch : w->top;
	if (*end > last)
		*end = last;
}

static void repos_draw(WIN *w, GRECT *clip)
{
	static const char *const t[] = { "Repository", "Have", "Latest", "State", "Folder" };
	short cols = w->work.w / cw, cn = col_name(cols), x[5];
	long row, end;
	x[0] = 1;
	x[1] = x[0] + cn + 1;
	x[2] = x[1] + C_HAVE;
	x[3] = x[2] + C_LATEST;
	x[4] = x[3] + C_STATE;
	if (clip->y < w->work.y + w->head_h)
		column_titles(w, t, x, cols - x[4] >= 12 ? 5 : 4);
	rows_in(w, clip, &row, &end);
	for (; row < end; row++) {
		GRECT r;
		REPO *p;
		short y = w->work.y + w->head_h + (short)((row - w->top) * ch), sp, sel, xr;
		const char *st;
		r.x = w->work.x;
		r.y = y;
		r.w = w->work.w;
		r.h = ch;
		if (row >= nrepos) {
			fill(&r, 0);
			continue;
		}
		p = repos[row];
		sel = p->sel;
		xr = bar_by_xor(sel);
		if (xr)
			sel = 0;
		fill(&r, sel ? (colour ? pen[P_SEL] : 1) : 0);
		if (sliver(w, y)) {
			if (xr)
				row_xor(&r);
			continue;
		}
		st = state_of(p, &sp);
		if (row_begin(cols - 1) && row_cell(x[0], p->full, cn) &&
		    row_cell(x[1], p->have[0] ? p->have : "-", C_HAVE - 1) &&
		    row_cell(x[2], p->latest[0] ? p->latest : "-", C_LATEST - 1) &&
		    row_cell(x[3], st, C_STATE - 1) &&
		    (cols - x[4] < 12 || row_cell(x[4], p->folder, cols - x[4] - 1)) && !sel) {
			vswr_mode(vdi_h, 1);
			text_plain(vdi_h, r.x, y, row_line, row_len);
			if (xr)
				row_xor(&r);
			continue;
		}
		cell(r.x + x[0] * cw, y, p->full, cn, P_TEXT, sel, TX_LTR);
		cell(r.x + x[1] * cw, y, p->have[0] ? p->have : "-", C_HAVE - 1, P_TEXT, sel, TX_LTR);
		cell(r.x + x[2] * cw, y, p->latest[0] ? p->latest : "-", C_LATEST - 1, P_TEXT, sel, TX_LTR);
		cell(r.x + x[3] * cw, y, st, C_STATE - 1, sp, sel, TX_LTR);	/* its colour says it */
		if (cols - x[4] >= 12)
			cell(r.x + x[4] * cw, y, p->folder, cols - x[4] - 1, P_DIM, sel, TX_LTR);
		if (xr)
			row_xor(&r);
	}
}

static long repo_at(WIN *w, short my)
{
	long row = w->top + (my - w->work.y - w->head_h) / ch;
	return my < w->work.y + w->head_h || row >= nrepos ? -1 : row;
}

void repos_changed(void)
{
	char info[40];
	short k = found_new_count();
	w_repos.total = nrepos;
	if (cursor >= nrepos)
		cursor = nrepos ? nrepos - 1 : 0;
	if (k)
		snprintf(info, sizeof(info), "%d followed, %d new", nrepos, k);
	else
		snprintf(info, sizeof(info), "%d followed", nrepos);
	win_info(&w_repos, nrepos ? info : "");
	win_lines_changed(&w_repos);
	toolbar_redraw();
	menu_update();
}

void repo_redraw(REPO *r)
{
	short i;
	for (i = 0; i < nrepos; i++)
		if (repos[i] == r)
			win_redraw_lines(&w_repos, i, 1);
}

static void select_only(long row)
{
	short i, lo = -1, hi = -1, changed[2], n = 0, scrolled;
	long top = w_repos.top, had = repos_selected();
	for (i = 0; i < nrepos; i++)
		if (repos[i]->sel != (i == row)) {
			repos[i]->sel = (short)(i == row);
			if (n < 2)
				changed[n] = i;
			n++;
		}
	/* scrolled first: the row it brings into sight is drawn by it, and
	   only the rest of what changed after, in one pass with it */
	win_batch(1);
	if (row >= 0) {
		cursor = row;
		win_ensure_visible(&w_repos, row);
	}
	scrolled = w_repos.top != top;
	if (n > 2) {
		win_redraw(&w_repos, 0);
	} else {
		for (i = 0; i < n; i++) {
			if (scrolled && changed[i] == row)
				continue;
			/* in black and white on a 68000 the row on the screen is its
			   plain row, inverted when selected: turned over, not drawn */
			if (win_xor_line(&w_repos, changed[i]))
				continue;
			if (lo >= 0 && changed[i] - hi > 1) {	/* apart: each on its own */
				win_redraw_lines(&w_repos, lo, hi - lo + 1);
				lo = -1;
			}
			if (lo < 0)
				lo = changed[i];
			hi = changed[i];
		}
		if (lo >= 0)		/* next to each other: in one go */
			win_redraw_lines(&w_repos, lo, hi - lo + 1);
	}
	win_batch(0);
	/* the toolbar's Update follows a selection; one row for another
	   changes nothing there (a check of it every Down: an 8 MHz ST's 5 ms) */
	if (!(had > 0 && row >= 0))
		toolbar_redraw();
}

void repos_select_all(void)
{
	short i;
	for (i = 0; i < nrepos; i++)
		repos[i]->sel = 1;
	win_redraw(&w_repos, 0);
	toolbar_redraw();
}

/* what a copy did, on the status line, never an alert (D50) */
static void copied(int ok)
{
	status(ok ? "Copied to the clipboard." : "Couldn't write the clipboard.");
}

void repos_copy(void)
{
	SBUF b;
	short i;
	sb_init(&b);
	for (i = 0; i < nrepos; i++)
		if (repos[i]->sel)
			sb_printf(&b, "%s\r\n", repos[i]->full);
	if (b.len)
		copied(clip_put(b.s, b.len));
	sb_free(&b);
}

static void repos_click(WIN *w, short mx, short my, short clicks, short kstate)
{
	long row = repo_at(w, my);
	if (row < 0) {
		select_only(-1);
		return;
	}
	if (kstate & (K_LSHIFT | K_RSHIFT)) {
		repos[row]->sel = !repos[row]->sel;
		cursor = row;
		win_redraw_lines(w, row, 1);
		toolbar_redraw();
		return;
	}
	if ((kstate & K_CTRL) && cursor >= 0 && cursor < nrepos) {
		/* Control: the range from the last row clicked (the anchor) to
		   this one added (W7, as EMail, EFTP, EContact); the anchor stays */
		long a = cursor < row ? cursor : row, b = cursor < row ? row : cursor, i;
		for (i = a; i <= b; i++)
			repos[i]->sel = 1;
		win_redraw_lines(w, a, b - a + 1);
		toolbar_redraw();
		return;
	}
	select_only(row);
	if (clicks >= 2)
		repo_info(repos[row]);
}

static void repos_rclick(WIN *w, short mx, short my)
{
	static const char *const items[] = {
		"Get info...          ^I", "What's new...        ^L", "-",
		"Check for a release  ^R", "Update               ^D", "Download again", "-",
		"Copy                 ^C", "-", "Unfollow            Del"
	};
	static const short cmds[] = { C_INFO, C_NOTES, 0, C_CHECK, C_UPDATE, C_AGAIN, 0, C_COPY, 0, C_UNFOLLOW };
	long row = repo_at(w, my);
	short r;
	if (row < 0) {
		static const char *const empty[] = { "Find on GitHub...  ^F", "Follow...          ^N" };
		r = popup_m(mx, my, empty, 2);
		if (r >= 0)
			ui_command(r ? C_FOLLOW : C_FIND);
		return;
	}
	if (!repos[row]->sel)
		select_only(row);
	r = popup_m(mx, my, items, sizeof(items) / sizeof(items[0]));
	if (r >= 0 && cmds[r])
		ui_command(cmds[r]);
}

/* Up and Down in a list move a row, with Shift a page of rows - 1 (one
   line of context stays, as the bars page; W5, W6); key_shift tells Shift
   from the key's code too, as the AES may give kstate as it is when the
   key is read */
static long list_page(WIN *w, short kstate, short key)
{
	long rows = win_rows(w) - 1;
	return key_shift(kstate, key) ? (rows > 1 ? rows : 1) : 1;
}

static long list_step(long at, long total, int dir, long by)
{
	at += dir * by;
	return at < 0 ? 0 : at > total - 1 ? total - 1 : at;
}

static int repos_key(WIN *w, short kstate, short key)
{
	short scan = KEY_SCAN(key);
	if (!nrepos)
		return 0;
	switch (scan) {
	case 0x48:			/* up; with Shift a page (W6) */
	case 0x50:			/* down */
		select_only(list_step(cursor, nrepos, scan == 0x48 ? -1 : 1, list_page(w, kstate, key)));
		return 1;
	case 0x47:			/* Clr/Home: the first; Shift: the last */
		select_only(key_shift(kstate, key) ? nrepos - 1 : 0);
		return 1;
	case 0x1c:			/* Return */
	case 0x72:
		if (repos_selected() == 1)
			ui_command(C_INFO);
		return 1;
	case 0x53:			/* Delete */
		ui_command(C_UNFOLLOW);
		return 1;
	case 0x52:			/* Insert: the right-click menu, at the row */
		if (!repos_selected())
			select_only(cursor);
		repos_rclick(w, w->work.x + 4 * cw,
			     w->work.y + w->head_h + (short)((cursor - w->top) * ch) + ch);
		return 1;
	}
	return 0;
}

/* what didn't fit, or what went wrong */
static int repos_tip(WIN *w, short mx, short my, char *out, int size)
{
	long row = repo_at(w, my);
	REPO *r;
	if (row < 0)
		return 0;
	r = repos[row];
	if (r->note[0])
		snprintf(out, size, "%s|%s", r->full, r->note);
	else if (r->latest[0] && !r->latest_date[0])
		/* a tag, with no release: its source (decided 22 Nov 2026) */
		snprintf(out, size, "%s: tag %s, no release: its source|%s%s%s", r->full, r->latest,
			 r->have[0] ? r->have : "", !r->have[0] ? "Nothing downloaded yet" :
			 r->have_date[0] ? " downloaded on " : " downloaded", r->have[0] ? r->have_date : "");
	else if (r->latest[0])
		/* (What's new: 21 Nov 2026; the tip's two lines of 60, 3.4) */
		snprintf(out, size, "%s: %s published on %s|%s%s%s. What's new: ^L", r->full, r->latest,
			 r->latest_date, r->have[0] ? r->have : "", !r->have[0] ? "Nothing downloaded yet" :
			 r->have_date[0] ? " downloaded on " : " downloaded", r->have[0] ? r->have_date : "");
	else
		snprintf(out, size, "%s|Into %s", r->full, r->folder);
	return 1;
}

/* ---------------- what Find found ---------------- */

/* what was found, the job's memory handed over (malloc'ed, kept until
   the next search: in TT RAM, not in the program's BSS) */
static GHREPO *f_repos;
static GHUSER *f_owners;
static short nf_owners, showing_owners, have_owners;
static long f_sel = -1;
static char owners_title[80];

/* What's new... (^L): a repository's release notes in the pane in place of
   what Find found, which stays for Backspace (decided 21 Nov 2026). The text
   is gh_whats_new's; n_line holds where each line starts, wrapped to the
   pane's width when shown, a release's first line (its tag) marked by
   N_HEAD. In the heap, as Find's lists */
#define N_HEAD 0x40000000L
#define N_HANG(i) ((long)(i) << 24)	/* a wrapped line's indent, in characters (0-63) */
#define N_AT     0x00FFFFFFL		/* where it starts in the text */
static char *n_text;
static long *n_line, n_lines;
static short showing_notes;
static char n_since[48];
static char found_title[80], found_info[40];	/* what Backspace goes back to */
static long found_total;

static void notes_free(void)
{
	free(n_text);
	free(n_line);
	n_text = 0;
	n_line = 0;
	n_lines = 0;
	showing_notes = 0;
}

/* (at the end: new code last, 2.13) */
void found_set(const char *title, const char *info, long total);
long notes_wrap(const char *s, short cols, long *at);

void found_show_repos(const char *title, GHREPO *list, int n, long total, int an_owners)
{
	char info[40];
	free(f_repos);
	f_repos = list;
	showing_owners = 0;
	have_owners &= an_owners;	/* Backspace goes back to the owners only from theirs */
	if (total > n)
		snprintf(info, sizeof(info), "the first %d of %ld", n, total);
	else
		snprintf(info, sizeof(info), "%d", n);
	found_set(title, n ? info : "none", n);
}

void found_show_owners(const char *title, GHUSER *list, int n, long total)
{
	char info[40];
	free(f_owners);
	f_owners = list;
	nf_owners = (short)n;
	showing_owners = have_owners = 1;
	str_copy(owners_title, title, sizeof(owners_title));
	if (total > n)
		snprintf(info, sizeof(info), "the first %d of %ld", n, total);
	else
		snprintf(info, sizeof(info), "%d", n);
	found_set(title, n ? info : "none", n);
}

int found_back(void)
{
	char info[16];
	if (showing_notes) {
		notes_free();
		found_set(found_title, found_info, found_total);
		return 1;
	}
	if (showing_owners || !have_owners)
		return 0;
	showing_owners = 1;
	snprintf(info, sizeof(info), "%d", nf_owners);
	found_set(owners_title, info, nf_owners);
	return 1;
}

/* a line of the notes, without its '\n' and cut at its wrap: its length */
static long notes_line(long i, const char **s)
{
	long a = n_line[i] & N_AT, b = i + 1 < n_lines ? n_line[i + 1] & N_AT : (long)strlen(n_text);
	if (n_text[a] == '\f')
		a++;
	*s = n_text + a;
	while (b > a && (n_text[b - 1] == '\n' || n_text[b - 1] == ' '))
		b--;
	return b - a;
}

void found_copy(void)
{
	char line[90];
	if (showing_notes) {
		/* without the releases' form feeds */
		long k = (long)strlen(n_text), i, j = 0;
		char *c = malloc(k + 1);
		if (!c) {
			copied(0);
			return;
		}
		for (i = 0; i < k; i++)
			if (n_text[i] != '\f')
				c[j++] = n_text[i];
		copied(clip_put(c, j));
		free(c);
		return;
	}
	if (f_sel < 0 || f_sel >= w_found.total)
		return;
	snprintf(line, sizeof(line), "%s", showing_owners ? f_owners[f_sel].login : f_repos[f_sel].full);
	copied(clip_put(line, (long)strlen(line)));
}

static void found_draw(WIN *w, GRECT *clip)
{
	static const char *const tr[] = { "Repository", "Stars", "Changed", "What it is" };
	static const char *const to[] = { "Owner" };
	short cols = w->work.w / cw, x[4], cn = cols >= 90 ? 32 : 26;
	long row, end;
	x[0] = 3;
	x[1] = x[0] + cn + 1;
	x[2] = x[1] + 7;
	x[3] = x[2] + 12;
	if (showing_notes) {
		const char *ti[1];
		ti[0] = n_since;
		if (clip->y < w->work.y + w->head_h)
			column_titles(w, ti, x, 1);
		rows_in(w, clip, &row, &end);
		for (; row < end; row++) {
			GRECT r;
			short y = w->work.y + w->head_h + (short)((row - w->top) * ch);
			char line[160];
			const char *s;
			long k;
			r.x = w->work.x;
			r.y = y;
			r.w = w->work.w;
			r.h = ch;
			fill(&r, 0);
			if (row >= w->total || sliver(w, y))
				continue;
			k = notes_line(row, &s);
			if (k > (long)sizeof(line) - 1)
				k = sizeof(line) - 1;
			memcpy(line, s, k);
			line[k] = 0;
			/* a release's line in the new release's colour; its notes plain,
			   in either direction (Hebrew notes read right to left) */
			if (n_line[row] & N_HEAD)
				cell(r.x + x[0] * cw, y, line, cols - x[0] - 1, P_NEW, 0, TX_LTR);
			else {
				short h = (short)(n_line[row] >> 24 & 0x3F);
				cell(r.x + (x[0] + 1 + h) * cw, y, line, cols - x[0] - 2 - h, P_TEXT, 0, 0);
			}
		}
		return;
	}
	if (clip->y >= w->work.y + w->head_h)
		;
	else if (showing_owners)
		column_titles(w, to, x, 1);
	else
		column_titles(w, tr, x, 4);
	rows_in(w, clip, &row, &end);
	for (; row < end; row++) {
		GRECT r;
		short y = w->work.y + w->head_h + (short)((row - w->top) * ch), sel = row == f_sel, xr;
		char t[16];
		r.x = w->work.x;
		r.y = y;
		r.w = w->work.w;
		r.h = ch;
		xr = row < w->total && bar_by_xor(sel);
		if (xr)
			sel = 0;
		fill(&r, row < w->total && sel ? (colour ? pen[P_SEL] : 1) : 0);
		if (row >= w->total || sliver(w, y)) {
			if (xr)
				row_xor(&r);
			continue;
		}
		if (showing_owners) {
			const GHUSER *u = &f_owners[row];
			cell(r.x + x[0] * cw, y, u->login, cn, P_TEXT, sel, TX_LTR);
			cell(r.x + (x[0] + cn + 1) * cw, y, u->org ? "organisation" : "person", 14, P_DIM, sel, TX_LTR);
			if (xr)
				row_xor(&r);
			continue;
		}
		{
			const GHREPO *g = &f_repos[row];
			/* a tick by what is followed already (the system font's check mark) */
			if (repo_find(g->full))
				cell(r.x + cw, y, "\x08", 1, P_OK, sel, TX_LTR);
			cell(r.x + x[0] * cw, y, g->full, cn, P_TEXT, sel, TX_LTR);
			snprintf(t, sizeof(t), "%6ld", g->stars);
			cell(r.x + x[1] * cw, y, t, 6, P_DIM, sel, TX_LTR);
			cell(r.x + x[2] * cw, y, g->pushed, 10, P_DIM, sel, TX_LTR);
			if (cols - x[3] > 4)
				cell(r.x + x[3] * cw, y, g->desc, cols - x[3] - 1, P_TEXT, sel, 0);
			if (xr)
				row_xor(&r);
		}
	}
}

static long found_at(WIN *w, short my)
{
	long row = w->top + (my - w->work.y - w->head_h) / ch;
	return my < w->work.y + w->head_h || row >= w->total ? -1 : row;
}

static void found_select(long row)
{
	long old = f_sel;
	f_sel = row;
	if (old >= 0)
		win_redraw_lines(&w_found, old, 1);
	if (row >= 0) {
		win_redraw_lines(&w_found, row, 1);
		win_ensure_visible(&w_found, row);
	}
}

/* the double click's action: an owner's repositories, or Follow */
static void found_open(long row)
{
	if (row < 0)
		return;
	if (showing_owners)
		owner_repos(f_owners[row].login);
	else
		follow(f_repos[row].full, f_repos[row].desc);
}

static void found_click(WIN *w, short mx, short my, short clicks, short kstate)
{
	long row = found_at(w, my);
	if (showing_notes)
		return;
	found_select(row);
	if (clicks >= 2)
		found_open(row);
}

static void found_rclick(WIN *w, short mx, short my)
{
	const char *items[5];
	short n = 0, r, back = -1;
	long row = found_at(w, my);
	if (showing_notes) {
		static const char *const notes[] = { "Copy the notes   ^C", "-", "Back       Backspace" };
		r = popup_m(mx, my, notes, 3);
		if (r == 0)
			found_copy();
		else if (r == 2)
			found_back();
		return;
	}
	if (row < 0) {
		static const char *const empty[] = { "Find on GitHub...  ^F" };
		if (popup_m(mx, my, empty, 1) == 0)
			ui_command(C_FIND);
		return;
	}
	found_select(row);
	items[n++] = showing_owners ? "Show the repositories" : "Follow...";
	items[n++] = "Copy            ^C";
	if (!showing_owners && have_owners) {
		items[n++] = "-";
		back = n;
		items[n++] = "Back to the owners  Backspace";
	}
	r = popup_m(mx, my, items, n);
	if (r == 0)
		found_open(row);
	else if (r == 1)
		found_copy();
	else if (r >= 0 && r == back)
		found_back();
}

static int found_key(WIN *w, short kstate, short key)
{
	short scan = KEY_SCAN(key);
	if (showing_notes) {
		long last = w->total - win_rows(w);
		if (last < 0)
			last = 0;
		switch (scan) {
		case 0x48:		/* a line; with Shift a page */
		case 0x50:
			win_scroll_to(w, list_step(w->top, last + 1, scan == 0x48 ? -1 : 1, list_page(w, kstate, key)));
			return 1;
		case 0x47:		/* Clr/Home: the start; Shift: the end */
			win_scroll_to(w, key_shift(kstate, key) ? last : 0);
			return 1;
		case 0x0e:		/* Backspace */
			found_back();
			return 1;
		case 0x52:		/* Insert */
			found_rclick(w, w->work.x + 4 * cw, w->work.y + w->head_h + ch);
			return 1;
		}
		return 0;
	}
	switch (scan) {
	case 0x48:
	case 0x50:
		if (w->total)
			found_select(list_step(f_sel, w->total, scan == 0x48 ? -1 : 1, list_page(w, kstate, key)));
		return 1;
	case 0x47:			/* Clr/Home: the first; Shift: the last */
		if (w->total)
			found_select(key_shift(kstate, key) ? w->total - 1 : 0);
		return 1;
	case 0x1c:
	case 0x72:
		found_open(f_sel);
		return 1;
	case 0x0e:			/* Backspace */
		found_back();
		return 1;
	case 0x52:			/* Insert */
		if (f_sel >= 0)
			found_rclick(w, w->work.x + 4 * cw, w->work.y + w->head_h + (short)((f_sel - w->top) * ch) + ch);
		return 1;
	}
	return 0;
}

static int found_tip(WIN *w, short mx, short my, char *out, int size)
{
	long row = found_at(w, my);
	if (row < 0 || showing_owners || showing_notes)
		return 0;
	snprintf(out, size, "%s%s|%s", f_repos[row].full, f_repos[row].archived ? " (archived)" :
		 f_repos[row].fork ? " (a fork)" : "", f_repos[row].desc[0] ? f_repos[row].desc : "No description");
	return 1;
}

void lists_init(void)
{
	str_copy(w_repos.title, "Following", sizeof(w_repos.title));
	w_repos.draw = repos_draw;
	w_repos.click = repos_click;
	w_repos.rclick = repos_rclick;
	w_repos.key = repos_key;
	w_repos.tip = repos_tip;
	w_repos.total = nrepos;
	str_copy(w_found.title, "Find", sizeof(w_found.title));
	str_copy(w_found.info, "^F looks on GitHub", sizeof(w_found.info));
	str_copy(found_title, w_found.title, sizeof(found_title));
	str_copy(found_info, w_found.info, sizeof(found_info));
	w_found.draw = found_draw;
	w_found.click = found_click;
	w_found.rclick = found_rclick;
	w_found.key = found_key;
	w_found.tip = found_tip;
}

/* the lines' starts, the text wrapped at a space to cols (a word longer
   than that cut); a release's first line (its form feed) marked. The
   count */
long notes_wrap(const char *s, short cols, long *at)
{
	long n = 0;
	const char *p = s;
	short hang = 0;		/* the indent of the lines a long one wraps to */
	int first = 1;		/* p starts a line of the text, not a wrapped part */
	if (cols < 20)
		cols = 20;
	while (*p) {
		const char *e = p, *cut = 0;
		short k, room;
		int head = *p == '\f';
		if (head)
			e++;
		if (first) {
			/* a list item's text lines up under its text, not its dash */
			const char *q = e;
			while (*q == ' ')
				q++;
			hang = (short)(q - e) + (q[0] == '-' && q[1] == ' ' ? 2 : 0);
			if (hang > cols / 2)
				hang = 0;
		}
		room = first ? cols : cols - hang;
		k = 0;
		while (*e && *e != '\n' && k < room) {
			if (*e == ' ')
				cut = e;
			e++;
			k++;
		}
		if (at)
			at[n] = (p - s) | (head ? N_HEAD : 0) | (first ? 0 : N_HANG(hang));
		n++;
		first = 0;
		if (*e && *e != '\n' && cut && cut - p > room / 3) {
			e = cut + 1;	/* the space goes */
		} else if (*e == '\n') {
			e++;
			first = 1;
		} else if (!*e) {
			first = 1;
		}
		p = e;
	}
	return n;
}

void found_show_notes(const char *full, const char *since, char *text, int n)
{
	short cols = w_found.work.w / cw - 4;
	long k = notes_wrap(text, cols, 0);
	long *at = malloc((k + 1) * sizeof(long));
	char title[80], info[40];
	if (!at) {
		free(text);
		alert(1, "[3][Not enough memory.][ OK ]");
		return;
	}
	notes_wrap(text, cols, at);
	free(n_text);
	free(n_line);
	n_text = text;
	n_line = at;
	n_lines = k;
	showing_notes = 1;
	str_copy(n_since, since, sizeof(n_since));
	snprintf(title, sizeof(title), "What's new: %.60s", full);
	snprintf(info, sizeof(info), "%d release%s  Backspace: back", n, n == 1 ? "" : "s");
	win_title(&w_found, title);
	win_info(&w_found, info);
	w_found.total = k;
	w_found.top = 0;
	f_sel = -1;
	win_lines_changed(&w_found);
	win_focus(&w_found);
}

void found_set(const char *title, const char *info, long total)
{
	if (title != found_title) {
		notes_free();
		str_copy(found_title, title, sizeof(found_title));
		str_copy(found_info, info, sizeof(found_info));
		found_total = total;
	}
	win_title(&w_found, title);
	win_info(&w_found, info);
	w_found.total = total;
	w_found.top = 0;
	f_sel = total ? 0 : -1;
	win_lines_changed(&w_found);
	win_focus(&w_found);
}
