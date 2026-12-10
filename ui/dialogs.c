/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * dialogs.c - EUpdate's dialogs, built in code (no .RSC file needed),
 * with EFTP's and EMail's builder: Find, Follow and Get info (where the
 * files go), Settings, the keys.
 */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include "ui.h"
#include "bidi.h"
#include "util.h"
#include "clip.h"
#include "field.h"
#include "dialog.h"
#include "alert.h"
#include "colours.h"

#define DMAX 80
#define TMAX 24

static OBJECT tree[DMAX];
static TEDINFO ted[TMAX];
static char tmpl[TMAX][64], valid[TMAX][64];
static short nobj, nted, last_child;
static short band_obj;			/* the title band, 0 for none */
static short heb_was;			/* the Hebrew keyboard as the dialog opened: F10 in it, the window follows at the close */
static void (*heb_hook)(void);		/* the app's hook, held back while a dialog is up */
/* the fields that hold more than they show (field.c, the guidelines 5.4):
   the Follow dialog has ten */
#define NLF 12
static LFIELD lfs[NLF];
static short nlf;

/* ---------------- builder ---------------- */

static void d_begin(short w, short h)
{
	nlf = 0;
	band_obj = 0;
	lf_forget(tree);
	memset(tree, 0, sizeof(tree));
	nobj = 1;
	nted = 0;
	last_child = 0;
	tree[0].ob_next = -1;
	tree[0].ob_head = tree[0].ob_tail = -1;
	tree[0].ob_type = G_BOX;
	tree[0].ob_state = OUTLINED;
	tree[0].ob_spec = 0x00021100L;
	tree[0].ob_width = w;
	tree[0].ob_height = h;
}

static short d_add(short type, short flags, short state, long spec, short x, short y, short w, short h)
{
	short i = nobj++;
	OBJECT *o = &tree[i];
	o->ob_next = 0;
	o->ob_head = o->ob_tail = -1;
	o->ob_type = type;
	o->ob_flags = flags;
	o->ob_state = state;
	o->ob_spec = spec;
	o->ob_x = x;
	o->ob_y = y;
	o->ob_width = w;
	o->ob_height = h;
	if (last_child)
		tree[last_child].ob_next = i;
	else
		tree[0].ob_head = i;
	tree[0].ob_tail = i;
	last_child = i;
	return i;
}

static short d_text(short x, short y, const char *s)
{
	return d_add(G_STRING, 0, 0, (long)s, x, y, (short)strlen(s), 1);
}

/* an editable field showing show characters of buf, which holds cap
   (cap + 1 bytes); when that is more, the field scrolls (field.c) */
static short d_edit(short x, short y, char *buf, short show, short cap, char kind)
{
	TEDINFO *t = &ted[nted];
	short i, o;
	if (show > 60)
		show = 60;
	for (i = 0; i < show; i++) {
		tmpl[nted][i] = '_';
		valid[nted][i] = kind;
	}
	tmpl[nted][show] = valid[nted][show] = 0;
	if (cap > show && nlf == NLF)
		cap = show;			/* no room for one more: as GEM's */
	if (cap <= show)
		buf[cap] = 0;
	t->te_ptext = buf;
	t->te_ptmplt = tmpl[nted];
	t->te_pvalid = valid[nted];
	t->te_font = 3;
	t->te_just = 0;
	t->te_color = 0x1180;
	t->te_thickness = 0;
	t->te_txtlen = (cap < show ? cap : show) + 1;
	t->te_tmplen = show + 1;
	nted++;
	o = d_add(G_FTEXT, EDITABLE, 0, (long)t, x, y, show, 1);
	if (cap > show)
		lf_init(&lfs[nlf++], tree, o, buf, cap, 0);
	return o;
}

static short d_button(short x, short y, short w, const char *s, short flags)
{
	return d_add(G_BUTTON, SELECTABLE | flags, 0, (long)s, x, y, w, 1);
}

static void d_end(void)
{
	tree[last_child].ob_next = 0;
	tree[nobj - 1].ob_flags |= LASTOB;
	/* rsrc_obfix's sum without an AES call for each object (Settings'
	   hundred took 45 ms on a stock Falcon: the guidelines' Speed) */
	rsrc_obfix_all(tree, nobj);
	dlg_3d(tree);			/* the AES's 3D look, where it has one (5.6) */
}

/* ---------------- password fields ----------------
 * GEM's text fields can't hide what they show, so a password field is a
 * long field (field.c) shown as stars, with common's eye next to it
 * (eye.c) that shows it in clear; secret: never copied or cut out, shown
 * or not (the guidelines 4.4; C12). The dialogs run on common's dlg_do
 * (C11), which takes the long fields' keys and the eye's click. */

/* a tick box, 16 pixels square, and the tick in it */
static const char *tick_art[16] = {
	"................",
	".##############.",
	".#............#.",
	".#..........#.#.",
	".#.........##.#.",
	".#........##..#.",
	".#.......##...#.",
	".#.##...##....#.",
	".#.###.##.....#.",
	".#..####......#.",
	".#...##.......#.",
	".#............#.",
	".#............#.",
	".#............#.",
	".##############.",
	"................",
};
static unsigned short tick_on[16], tick_off[16];
static BITBLK tick_on_blk, tick_off_blk;

static void make_ticks(void)
{
	/* half height on 8-pixel screens: every other line, and the frame */
	short tall = gl_hchar >= 16, rows = tall ? 16 : 8, r, c;
	for (r = 0; r < rows; r++) {
		const char *src = tick_art[tall ? r : (r == rows - 1 ? 14 : r * 2 + (r ? 0 : 1))];
		unsigned short v = 0, frame = 0;
		for (c = 0; c < 16; c++) {
			v = (unsigned short)((v << 1) | (src[c] == '#'));
			frame = (unsigned short)((frame << 1) | (src[c] == '#' && (c == 1 || c == 14 || r == 0 || r == rows - 1 ||
										(tall && (r == 1 || r == 14)))));
		}
		tick_on[r] = v;
		tick_off[r] = tall ? (r == 1 || r == 14 ? v : (r == 0 || r == 15 ? 0 : 0x4002)) : (r == 0 || r == rows - 1 ? v : 0x4002);
	}
	tick_on_blk.bi_pdata = tick_on;
	tick_off_blk.bi_pdata = tick_off;
	tick_on_blk.bi_wb = tick_off_blk.bi_wb = 2;
	tick_on_blk.bi_hl = tick_off_blk.bi_hl = rows;
	tick_on_blk.bi_color = tick_off_blk.bi_color = 1;
}
/* a field in a thin frame: every field typed into has one (the
   guidelines, 5.7) */
static short d_field(short x, short y, char *buf, short show, short cap, char kind)
{
	short i = d_edit(x, y, buf, show, cap, kind);
	TEDINFO *t = (TEDINFO *)tree[i].ob_spec;
	tree[i].ob_type = G_FBOXTEXT;
	t->te_thickness = -1;
	t->te_color = 0x1180;
	return i;
}

/* a password field showing show characters of real, which holds cap */
static short d_pass(short x, short y, char *real, short show, short cap)
{
	short f = d_field(x, y, real, show, cap, 'X');
	LFIELD *lf = lf_of(tree, f);
	void *eye;
	if (lf) {
		lf->mask = '*';
		lf->secret = 1;
		lf_view(lf);
		eye = lf_eye_image(lf);
		if (eye)
			lf_eye_set(lf, d_add(G_IMAGE, TOUCHEXIT, 0, (long)eye, x + show + 1, y, 2, 1));
	}
	return f;
}

/* the band's badge after F10 (dlg_do draws the band again, its badge a
   child of it that draws itself): nothing more to draw */
static void band_badge(OBJECT *t, short band)
{
	(void)t;
	(void)band;
}

/* a dialog's start and end round dlg_do: F10 in it switches the Hebrew
   keyboard, its badge on the band; the window's toolbar and menu follow
   when the dialog has closed, not under it */
static short heb_depth;		/* dialogs open (one over another: the outer one's close follows) */

static void heb_begin(void)
{
	if (heb_depth++)
		return;
	heb_was = hebrew_kbd;
	heb_hook = hebrew_kbd_hook;
	hebrew_kbd_hook = 0;
	dlg_badge = band_badge;
}

static void heb_end(void)
{
	if (--heb_depth)
		return;
	hebrew_kbd_hook = heb_hook;
	if (hebrew_kbd != heb_was && hebrew_kbd_hook)
		hebrew_kbd_hook();	/* F10 in the dialog: the toolbar's badge */
}

static short d_do(const char *name, short edit)
{
	short x, y, w, h, r;
	dlg_name(name);
	if (band_obj)
		dlg_band(band_obj);	/* in a window its title bar names it */
	dlg_open(tree, &x, &y, &w, &h);	/* over the screen, or in a window (3.5) */
	heb_begin();
	r = dlg_do(tree, edit, 0) & 0x7fff;
	dlg_close();
	heb_end();
	tree[r].ob_state &= ~SELECTED;
	return r;
}

/* ---------------- settings ---------------- */

/* ---------------- settings ----------------
 * EMail's Settings dialog: a black title band, a list of parts on the
 * left (the chosen one in a black bar) and that part's settings on the
 * right: ticks (a box that is crossed when on, clicked on the box or its
 * words), framed fields and choice buttons that open a list. */

enum {
	T_FETCH, T_SHORTEN, T_COLOUR, T_DSP, T_UNZIP, T_NOW, T_DIRECT,
	/* choices, one of a group: when to check; what Find looks for */
	T_NEVER, T_START, T_EVERY, T_REPOS, T_OWNERS, NT
};
static short s_on[NT];

/* the group of choices a tick belongs to, 0 for none */
static int group_of(short var)
{
	return var >= T_REPOS ? 2 : var >= T_NEVER ? 1 : 0;
}
#define NTICK 12
static short tick_box[NTICK], tick_lbl[NTICK], tick_var[NTICK], nticks;
static short page_of[DMAX], npages, cur_page, page_tab[1 + 5];	/* from 1: a page's tab */
static short page_box;		/* the parts' area, drawn again for another part */

static TEDINFO *d_ted(const char *text, short just, short color)
{
	TEDINFO *t = &ted[nted++];
	t->te_ptext = (char *)text;
	t->te_ptmplt = "";
	t->te_pvalid = "";
	t->te_font = 3;
	t->te_just = just;
	t->te_color = color;
	t->te_thickness = 0;
	t->te_txtlen = (short)strlen(text) + 1;
	t->te_tmplen = 1;
	return t;
}

/* the Hebrew keyboard's badge at the band's right end (decided 6 Nov 2026,
   guideline 5.3): a user-defined object over the band, its child, drawn
   by the AES whenever the band is; nothing while the keyboard is off */
#define G_USERDEF 24
typedef struct {
	OBJECT *pb_tree;
	short pb_obj, pb_prevstate, pb_currstate;
	short pb_x, pb_y, pb_w, pb_h, pb_xc, pb_yc, pb_wc, pb_hc;
	long pb_parm;
} PARMBLK;
typedef struct {
	short (*ub_code)(PARMBLK *);
	long ub_parm;
} USERBLK;

static short badge_draw(PARMBLK *pb)
{
	short c[4];
	if (!hebrew_kbd)
		return 0;
	c[0] = pb->pb_xc;
	c[1] = pb->pb_yc;
	c[2] = pb->pb_xc + pb->pb_wc - 1;
	c[3] = pb->pb_yc + pb->pb_hc - 1;
	font_sys_push();		/* the band's font: it sets the badge's size */
	vs_clip(vdi_h, 1, c);
	hebrew_badge_right(vdi_h, pb->pb_x, pb->pb_y, pb->pb_w, pb->pb_h, 0);	/* white on black */
	vs_clip(vdi_h, 0, c);
	font_sys_pop();
	return 0;
}

static USERBLK badge_ub = { badge_draw, 0 };

/* black band across the top, white title */
static void d_band(short w, const char *title)
{
	short b;
	OBJECT *o;
	band_obj = d_add(G_BOXTEXT, 0, 0, (long)d_ted(title, 0, 0x1071), 0, 0, w, 1);
	b = nobj++;			/* the badge: the band's one child, all of it */
	o = &tree[b];
	memset(o, 0, sizeof(*o));
	o->ob_next = band_obj;
	o->ob_head = o->ob_tail = -1;
	o->ob_type = G_USERDEF;
	o->ob_spec = (long)&badge_ub;
	o->ob_width = w;
	o->ob_height = 1;
	tree[band_obj].ob_head = tree[band_obj].ob_tail = b;
}

static short d_tick(short x, short y, const char *label, short var)
{
	short k = nticks++;
	tick_var[k] = var;
	if (!tick_on_blk.bi_pdata)
		make_ticks();
	tick_box[k] = d_add(G_IMAGE, TOUCHEXIT, 0, (long)(s_on[var] ? &tick_on_blk : &tick_off_blk), x, y, 2, 1);
	tick_lbl[k] = d_add(G_STRING, TOUCHEXIT, 0, (long)label, x + 3, y, (short)strlen(label), 1);
	return k;
}

/* a radio button, one of a group (D23, D24: the Checks schedule, what Find
   looks for): an AES button 9 wide, chosen = SELECTED (pressed in where the
   AES draws 3D, turned over where it is flat), kept by tick_hit, not the
   AES. A tick's slot with no label */
static short d_radio(short x, short y, const char *label, short var)
{
	short k = nticks++;
	tick_var[k] = var;
	tick_box[k] = d_add(G_BUTTON, TOUCHEXIT | RBUTTON, s_on[var] ? SELECTED : 0, (long)label, x, y, 9, 1);
	tick_lbl[k] = -1;
	return k;
}

static void tick_draw(short k)
{
	if (tree[tick_box[k]].ob_type == G_BUTTON) {
		if (s_on[tick_var[k]])
			tree[tick_box[k]].ob_state |= SELECTED;
		else
			tree[tick_box[k]].ob_state &= ~SELECTED;
	} else {
		tree[tick_box[k]].ob_spec = (long)(s_on[tick_var[k]] ? &tick_on_blk : &tick_off_blk);
	}
	dlg_draw(tree, tick_box[k]);
}


/* rows of a part, with some air between them: row n of a part starting
   at line y is n lines and n gaps down (6 pixels with the 16-pixel font) */
static short row_y0, row_gap;
#define ROW(n) ((short)((row_y0 + (n)) | ((2 + (n) * row_gap) << 8)))

static void rows_at(short y)
{
	row_y0 = y;
	row_gap = (short)(gl_hchar * 3 / 8);
}

/* objects added from here on belong to page p (0: always shown) */
static short adding_page;

static void page_mark(short from)
{
	short i;
	for (i = from; i < nobj; i++)
		page_of[i] = adding_page;
}

static void show_page(short p, int draw)
{
	short i;
	cur_page = p;
	for (i = 1; i < nobj; i++) {
		if (!page_of[i])
			continue;
		if (page_of[i] == p) {
			tree[i].ob_flags &= ~HIDETREE;
			if (tree[i].ob_type == G_FTEXT || tree[i].ob_type == G_FBOXTEXT)
				tree[i].ob_flags |= EDITABLE;
		} else {
			tree[i].ob_flags |= HIDETREE;
			tree[i].ob_flags &= ~EDITABLE;
		}
	}
	/* the chosen part in a black bar, as the title band: not SELECTED,
	   which an AES drawing 3D shows by inverting its grey (dark green
	   with 256 colours) */
	for (i = 1; i <= npages; i++)
		((TEDINFO *)tree[page_tab[i]].ob_spec)->te_color = i == p ? 0x1071 : 0x1180;
	if (draw) {
		short k;
		for (k = 1; k <= npages; k++)
			dlg_draw(tree, page_tab[k]);
		/* with a margin: a framed field's frame lies a pixel or two
		   outside it */
		dlg_draw(tree, page_box);
	}
}

static short first_edit(void)
{
	short i;
	for (i = 1; i < nobj; i++)
		if ((tree[i].ob_flags & EDITABLE) && !(tree[i].ob_flags & HIDETREE))
			return i;
	return 0;
}

/* a dialog that stays open while its own buttons act (ticks, pages, a
   folder chosen): drawn once, then dlg_do again and again. Over the
   screen on TOS; where the AES runs several programs at once, in a
   window of its own with the dialog's name, movable (the guidelines,
   3.5), so what is drawn again goes through dlg_draw */
static void open_box(const char *name)
{
	short x, y, w, h;
	dlg_name(name);
	if (band_obj)
		dlg_band(band_obj);	/* in a window its title bar names it */
	dlg_open(tree, &x, &y, &w, &h);
	heb_begin();
}

static void close_box(short r)
{
	dlg_close();
	heb_end();
	tree[r].ob_state &= ~SELECTED;
}

/* a tick clicked (its box or its words): turned over, or, in a group
   of choices, chosen; 1 if r was one */
static int tick_hit(short r)
{
	short k, j;
	for (k = 0; k < nticks; k++)
		if (r == tick_box[k] || r == tick_lbl[k])
			break;
	if (k == nticks)
		return 0;
	if (tree[r].ob_type != G_BUTTON)
		tree[r].ob_state &= ~SELECTED;
	if (tree[r].ob_state & DISABLED)
		return 1;		/* greyed: it stays as it is */
	if (group_of(tick_var[k])) {
		for (j = 0; j < nticks; j++)
			if (group_of(tick_var[j]) == group_of(tick_var[k]) && s_on[tick_var[j]] != (j == k)) {
				s_on[tick_var[j]] = j == k;
				tick_draw(j);
			}
	} else {
		s_on[tick_var[k]] = !s_on[tick_var[k]];
		tick_draw(k);
	}
	evnt_timer_(120);
	return 1;
}

/* ---------------- a line of text ---------------- */

int dlg_ask(const char *title, const char *label, char *buf, short len)
{
	static char field[128];
	short f, ok, w, show = len > 46 ? 46 : len;
	if (len > (short)sizeof(field) - 1)
		len = (short)sizeof(field) - 1;
	w = show + 6 > 40 ? show + 6 : 40;
	str_copy(field, buf, sizeof(field));
	d_begin(w, 8);
	d_band(w, title);
	d_text(2, 2, label);
	f = d_field(2, 4, field, show, len, 'X');
	d_button(w - 24, 6, 10, "Cancel", EXIT);
	ok = d_button(w - 12, 6, 10, "OK", EXIT | DEFAULT);
	d_end();
	if (d_do(title + strspn(title, " "), f) != ok || !str_trim(field)[0])
		return 0;
	str_copy(buf, field, len + 1);
	return 1;
}

/* ---------------- Find ---------------- */

int find_dialog(char *text, int size, int *owners)
{
	static char field[100];
	short f, ok;
	str_copy(field, text, sizeof(field));
	nticks = 0;
	s_on[T_REPOS] = !*owners;
	s_on[T_OWNERS] = *owners;
	d_begin(48, 10);
	d_band(48, " Find on GitHub");
	rows_at(2);
	d_add(G_STRING, 0, 0, (long)"Look for", 2, ROW(0), 8, 1);
	f = d_field(11, ROW(0), field, 34, (short)(size < (int)sizeof(field) ? size - 1 : (int)sizeof(field) - 1), 'X');
	d_radio(11, ROW(1), "Names", T_REPOS);	/* the words decided, 10 Nov 2026 */
	d_radio(21, ROW(1), "Owners", T_OWNERS);
	d_text(5, ROW(2), "(a double click lists their repositories)");
	d_button(24, 8, 10, "Cancel", EXIT);
	ok = d_button(36, 8, 10, "Find", EXIT | DEFAULT);
	d_end();
	open_box("Find on GitHub");
	for (;;) {
		short r = dlg_do(tree, f, 0) & 0x7fff;
		if (tick_hit(r))
			continue;
		close_box(r);
		if (r != ok || !str_trim(field)[0])
			return 0;
		str_copy(text, field, size);
		*owners = s_on[T_OWNERS];
		return 1;
	}
}

/* ---------------- Follow, and Get info ----------------
 * Where a repository's files go: its folder, which of a release's files
 * (empty: the zip if there is one, else all), whether a zip is unpacked,
 * and up to four rules for files that go elsewhere (desk accessories to
 * the boot drive's root) or nowhere ("-": another machine's edition). */

/* as long as the settings are (store.h): the fields scroll */
static char fl_folder[160], fl_files[40], fl_names[NRULE][40], fl_rfolder[NRULE][120];
static char fl_l1[64], fl_l2[64], fl_l3[64];

/* the Atari folder, chosen with the file selector */
static int pick_folder(char *dir, int size, const char *title)
{
	char path[200], name[20] = "", *b;
	short btn = 0;
	if (dir[0] && dir[0] != '-')
		snprintf(path, sizeof(path), "%s%s*.*", dir, dir[strlen(dir) - 1] == '\\' ? "" : "\\");
	else
		snprintf(path, sizeof(path), "%c:\\*.*", 'A' + (int)Dgetdrv());
	if (!fsel_exinput(path, name, &btn, title) || !btn)
		return 0;
	b = strrchr(path, '\\');
	if (b)
		b[1] = 0;
	if (strlen(path) > 3)		/* "C:\NET\" -> "C:\NET"; a root keeps its '\' */
		path[strlen(path) - 1] = 0;
	str_copy(dir, path, size);
	return 1;
}

int dlg_follow(REPO *r, const char *desc, int is_new, int *now)
{
	short f_folder, f_rule[NRULE], b_folder, b_rule[NRULE], b_new = -1, ok, k, i, y, r2;
	str_copy(fl_folder, r->folder, sizeof(fl_folder));
	str_copy(fl_files, r->files, sizeof(fl_files));
	for (k = 0; k < NRULE; k++) {
		str_copy(fl_names[k], r->rule[k].names, sizeof(fl_names[k]));
		str_copy(fl_rfolder[k], r->rule[k].folder, sizeof(fl_rfolder[k]));
	}
	snprintf(fl_l1, sizeof(fl_l1), "%.62s", desc && desc[0] ? desc : r->full);
	if (r->latest[0] && !r->latest_date[0])	/* a tag, no release (gh_latest) */
		snprintf(fl_l2, sizeof(fl_l2), "Latest tag %.20s, no release: its source", r->latest);
	else if (r->latest[0])
		snprintf(fl_l2, sizeof(fl_l2), "Latest release %.20s, published %s", r->latest, r->latest_date);
	else
		snprintf(fl_l2, sizeof(fl_l2), "%.*s", is_new ? 62 : 44, r->note[0] ? r->note : "Its releases aren't known yet");
	if (r->have[0])
		snprintf(fl_l3, sizeof(fl_l3), "Downloaded %.20s%s%s", r->have, r->have_date[0] ? " on " : "",
			 r->have_date);
	else
		str_copy(fl_l3, "Nothing downloaded yet", sizeof(fl_l3));
	nticks = 0;
	s_on[T_UNZIP] = r->unzip;
	s_on[T_NOW] = *now;
	d_begin(64, 21);
	{
		static char band[90];
		snprintf(band, sizeof(band), " %s %s", is_new ? "Follow" : "", r->full);
		d_band(64, is_new ? band : band + 1);
	}
	rows_at(2);
	if (dlg_3d_ok())
		row_gap = (short)(gl_hchar / 2);	/* raised buttons, one under another */
	d_text(2, ROW(0), fl_l1);
	d_text(2, ROW(1), fl_l2);
	y = 2;
	if (!is_new)		/* (21 Nov 2026: OK, then the notes in Find's pane) */
		b_new = d_button(48, ROW(1), 14, "What's new...", EXIT);
	if (!is_new) {
		d_text(2, ROW(y), fl_l3);
		y++;
	}
	d_add(G_STRING, 0, 0, (long)"Folder", 2, ROW(y), 6, 1);
	f_folder = d_field(10, ROW(y), fl_folder, 40, sizeof(fl_folder) - 1, 'X');
	b_folder = d_button(52, ROW(y), 10, "Choose...", EXIT);
	y++;
	d_add(G_STRING, 0, 0, (long)"Files", 2, ROW(y), 5, 1);
	d_field(10, ROW(y), fl_files, 24, sizeof(fl_files) - 1, 'X');
	d_text(36, ROW(y), "empty: the zip, or all");
	y++;
	d_tick(2, ROW(y), "Unpack a .zip into the folder", T_UNZIP);
	y++;
	d_text(2, ROW(y), "These go elsewhere (\"-\": left out), the first that names them:");
	y++;
	for (k = 0; k < NRULE; k++, y++) {
		d_field(2, ROW(y), fl_names[k], 24, sizeof(fl_names[k]) - 1, 'X');
		d_text(28, ROW(y), "->");
		f_rule[k] = d_field(32, ROW(y), fl_rfolder[k], 22, sizeof(fl_rfolder[k]) - 1, 'X');
		b_rule[k] = d_button(56, ROW(y), 6, "...", EXIT);
	}
	if (is_new)
		d_tick(2, 19, "Download the latest release now", T_NOW);
	d_button(40, 19, 10, "Cancel", EXIT);
	ok = d_button(52, 19, 10, is_new ? "Follow" : "OK", EXIT | DEFAULT);
	d_end();
	open_box(is_new ? "Follow" : "Get info");
	for (;;) {
		r2 = dlg_do(tree, f_folder, 0) & 0x7fff;
		if (tick_hit(r2))
			continue;
		if (r2 == b_folder || (r2 >= b_rule[0] && r2 <= b_rule[NRULE - 1])) {
			tree[r2].ob_state &= ~SELECTED;
			for (k = 0; k < NRULE && r2 != b_rule[k]; k++)
				;
			if (k == NRULE)
				pick_folder(fl_folder, sizeof(fl_folder), "Where its files go");
			else
				pick_folder(fl_rfolder[k], sizeof(fl_rfolder[k]), "Where these files go");
			{
				LFIELD *lf = lf_of(tree, k == NRULE ? f_folder : f_rule[k]);
				if (lf)
					lf_end(lf);	/* the folder chosen, shown */
			}
			dlg_draw(tree, 0);
			continue;
		}
		close_box(r2);
		if (r2 != ok && r2 != b_new)
			return 0;
		break;
	}
	str_copy(r->folder, str_trim(fl_folder), sizeof(r->folder));
	str_copy(r->files, str_trim(fl_files), sizeof(r->files));
	r->unzip = s_on[T_UNZIP];
	*now = s_on[T_NOW];
	memset(r->rule, 0, sizeof(r->rule));
	for (k = i = 0; k < NRULE; k++)
		if (str_trim(fl_names[k])[0] && str_trim(fl_rfolder[k])[0]) {
			str_copy(r->rule[i].names, fl_names[k], sizeof(r->rule[i].names));
			str_copy(r->rule[i].folder, fl_rfolder[k], sizeof(r->rule[i].folder));
			i++;
		}
	return r2 == b_new ? 2 : 1;
}

/* ---------------- settings ----------------
 * The family's Settings dialog (EMail's, EFTP's): a black title band,
 * the parts in a list on the left, the chosen part's settings on the
 * right. */

static char s_hours[4], s_token[100], s_gate[64], s_gateport[6];

static void part_checks(short x, short y)
{
	rows_at(y);
	d_add(G_STRING, 0, 0, (long)"Look for new releases", x, ROW(0), 21, 1);
	/* one of three, as radio buttons (the words decided, 10 Nov 2026) */
	d_radio(x, ROW(1), "Never", T_NEVER);
	d_radio(x + 10, ROW(1), "At start", T_START);
	d_radio(x + 20, ROW(1), "Every", T_EVERY);
	d_field(x + 30, ROW(1), s_hours, 3, 3, '9');
	d_add(G_STRING, 0, 0, (long)"hours", x + 34, ROW(1), 5, 1);
	d_tick(x, ROW(3), "Download what is new, not only say so", T_FETCH);
}

static void part_files(short x, short y)
{
	rows_at(y);
	d_tick(x, ROW(0), "Shorten long names to 8+3", T_SHORTEN);
}

static void part_github(short x, short y)
{
	rows_at(y);
	d_add(G_STRING, 0, 0, (long)"Token", x, ROW(0), 5, 1);
	d_pass(x + 6, ROW(0), s_token, 30, sizeof(s_token) - 1);
}

static void part_look(short x, short y)
{
	rows_at(y);
	d_tick(x, ROW(0), "Use colours", T_COLOUR);
}

/* the family's Gateway page (the guidelines' Settings, 7.3, 7.4; the
   page was Secure until 2 Dec 2026): how EUpdate reaches GitHub, in the
   same words as every app's; the DSP's tick under Direct connection, as
   ECal's, EContact's and EMail's (from Advanced, gone 3 Dec 2026) */
static void part_gateway(short x, short y)
{
	rows_at(y);
	d_tick(x, ROW(0), "Direct connection", T_DIRECT);
	d_add(G_STRING, 0, 0, (long)"TLS on this Atari (68020 or better)", x + 3, ROW(1), 35, 1);
	d_tick(x + 3, ROW(2), "Check certificates on the DSP", T_DSP);
	d_add(G_STRING, 0, 0, (long)"Through the Gateway:", x, ROW(4), 20, 1);
	d_add(G_STRING, 0, 0, (long)"Address", x + 3, ROW(5), 7, 1);
	d_field(x + 11, ROW(5), s_gate, 26, sizeof(s_gate) - 1, 'X');
	d_add(G_STRING, 0, 0, (long)"Port", x + 3, ROW(6), 4, 1);
	d_field(x + 11, ROW(6), s_gateport, 5, 5, '9');
}

/* a page's object reaching into the row of air above the buttons, or
   outside the pages' area, counted as common's settings_crowded does:
   0 is right. The rigs read it from the emulator's console (NatFeats) */
static void crowded_check(short button)
{
	char m[48];
	short i, n = 0, top = tree[page_box].ob_y, left = tree[page_box].ob_x;
	short bottom = (short)(tree[button].ob_y - gl_hchar);
	short right = (short)(left + tree[page_box].ob_width);
	for (i = 1; i < nobj; i++)
		if (page_of[i] && (tree[i].ob_y < top || tree[i].ob_x < left ||
				   tree[i].ob_y + tree[i].ob_height > bottom ||
				   tree[i].ob_x + tree[i].ob_width > right))
			n++;
	snprintf(m, sizeof(m), "EUpdate: settings_crowded=%d", n);
	nf_debug(m);
}

#define SW 13			/* the list's width */
#define SX (SW + 2)		/* where the settings start */
#define SH 15			/* the dialog's rows */
#define NPAGES 5

int dlg_settings(void)
{
	static const char *names[] = { "  Checks", "  Files", "  GitHub", "  Look", "  Gateway" };
	short k, from, gap = (short)(gl_hchar / 2), ok, r;
	snprintf(s_hours, sizeof(s_hours), "%d", opt.hours);
	str_copy(s_token, opt.token, sizeof(s_token));
	s_on[T_NEVER] = opt.check == CHECK_NEVER;
	s_on[T_START] = opt.check == CHECK_START;
	s_on[T_EVERY] = opt.check == CHECK_EVERY;
	s_on[T_FETCH] = opt.fetch;
	s_on[T_SHORTEN] = opt.shorten;
	s_on[T_COLOUR] = opt.colour;
	s_on[T_DSP] = opt.dsp;
	s_on[T_DIRECT] = opt.falcon > 0;
	str_copy(s_gate, opt.gate, sizeof(s_gate));
	snprintf(s_gateport, sizeof(s_gateport), "%u", opt.gateport);
	/* the fullest page (Gateway, 7 rows from row 2), the row of air, the
	   buttons and an empty row (no headings over the pages since 3 Dec
	   2026) */
	d_begin(SX + 42, SH);
	nticks = 0;
	npages = 0;
	adding_page = 0;
	memset(page_of, 0, sizeof(page_of));
	d_band(SX + 42, " Settings");
	/* the list: plain words on white, the chosen one in a black bar, a
	   line between it and the settings */
	d_add(G_BOX, 0, 0, 0x00001171L, SW, 1, (short)(0 | (1 << 8)), SH - 1);
	for (k = 0; k < NPAGES; k++) {
		npages++;
		page_tab[npages] = d_add(G_BOXTEXT, TOUCHEXIT, 0, (long)d_ted(names[k], 0, 0x1180),
					 0, (short)((2 + k * 2) | ((k * gap) << 8)),
					 (short)(SW | (0 << 8)), 1);
	}
	/* the pages' area ends a row above Cancel and OK (decided 2 Dec 2026):
	   a row of air under the last setting, and nothing of a page outside
	   the area, so a page switch, which draws the area again, leaves
	   nothing of the page before */
	page_box = d_add(G_IBOX, 0, 0, 0, SX - 1, 2, 42, SH - 5);
	/* no heading over a page: the list's black bar names it (decided 3 Dec
	   2026); its settings from row 2 */
	for (k = 1; k <= NPAGES; k++) {
		from = nobj;
		adding_page = k;
		switch (k) {
		case 1: part_checks(SX, 2); break;
		case 2: part_files(SX, 2); break;
		case 3: part_github(SX, 2); break;
		case 4: part_look(SX, 2); break;
		default: part_gateway(SX, 2);
		}
		page_mark(from);
	}
	adding_page = 0;
	d_button(SX + 18, SH - 2, 10, "Cancel", EXIT);
	ok = d_button(SX + 30, SH - 2, 10, "OK", EXIT | DEFAULT);
	d_end();
	crowded_check(ok);
	show_page(1, 0);
	open_box("Settings");
	for (;;) {
		r = dlg_do(tree, first_edit(), 0) & 0x7fff;
		if (tick_hit(r))
			continue;
		for (k = 1; k <= npages && r != page_tab[k]; k++)
			;
		if (k <= npages) {
			if (k != cur_page)
				show_page(k, 1);
			continue;
		}
		if (r == ok && s_on[T_EVERY] && (atoi(s_hours) < 1 || atoi(s_hours) > 168)) {
			/* refused, never changed quietly (D30; the words decided, 10 Nov
			   2026): the field kept as typed, its page shown to correct */
			tree[r].ob_state &= ~SELECTED;
			alert(1, "[1][Check every 1 to 168 hours.|Please type a number|from 1 to 168.][ OK ]");
			if (cur_page != 1)
				show_page(1, 0);
			dlg_draw(tree, 0);
			continue;
		}
		if (r == ok && (atol(s_gateport) < 1 || atol(s_gateport) > 65535L)) {
			tree[r].ob_state &= ~SELECTED;
			alert(1, "[1][The Gateway's port is|a number from 1 to 65535.][ OK ]");
			if (cur_page != 5)
				show_page(5, 0);
			dlg_draw(tree, 0);
			continue;
		}
		if (r == ok && s_on[T_DIRECT] && opt.falcon <= 0 && !dlg_direct_ok()) {
			/* Direct connection ticked: TLS.OVL loaded now, so what is
			   wrong is said at once (7.4); the tick taken off */
			tree[r].ob_state &= ~SELECTED;
			s_on[T_DIRECT] = 0;
			if (cur_page != 5)
				show_page(5, 0);
			dlg_draw(tree, 0);
			continue;
		}
		break;
	}
	close_box(r);
	if (r != ok)
		return 0;
	opt.check = s_on[T_EVERY] ? CHECK_EVERY : s_on[T_START] ? CHECK_START : CHECK_NEVER;
	if (atoi(s_hours) >= 1 && atoi(s_hours) <= 168)	/* else, not checking every few hours, kept */
		opt.hours = (short)atoi(s_hours);
	opt.fetch = s_on[T_FETCH];
	opt.shorten = s_on[T_SHORTEN];
	opt.colour = s_on[T_COLOUR];
	opt.dsp = s_on[T_DSP];
	opt.falcon = s_on[T_DIRECT];
	str_copy(opt.gate, str_trim(s_gate), sizeof(opt.gate));
	opt.gateport = (unsigned short)atol(s_gateport);
	str_copy(opt.token, str_trim(s_token), sizeof(opt.token));
	return 1;
}

/* ---------------- the keys (Help) ---------------- */

void keys_dialog(void)
{
	static const char *lines[] = {
		"^F  find on GitHub         ^N  follow owner/name",
		"^R  check for releases     ^D  update (the new ones)",
		"Return, double-click: Get info; in Find, follow",
		"   a repository or list an owner's repositories",
		"Backspace  back in the lower pane  Tab  the other list",
		"^I  get info: folder, files, where they go",
		"^L  what's new: the newer releases' notes",
		"Del unfollow               ^A  select all",
		"Shift+click  one more      Ctrl+click  a range",
		"Shift+Up, Down  a page     Clr/Home  first; Shift: last",
		"Insert  the row's menu",
		"^C  copy the names         (in dialogs ^C ^X ^V)",
		"^,  Settings               F10 Hebrew keyboard",
		"While EUpdate works: Esc or Stop ends it",
		"In a dialog: Esc empties the field, Undo cancels",
		"^U, ^Q  quit               Help  the user guide"
	};
	short i, n = (short)(sizeof(lines) / sizeof(lines[0]));
	d_begin(56, n + 6);
	d_add(G_STRING, 0, 0, (long)"Keys", 2, 1, 4, 1);
	for (i = 0; i < n; i++)
		d_text(3, 3 + i, lines[i]);
	d_button(44, n + 4, 10, "OK", EXIT | DEFAULT);
	d_end();
	d_do("Keys", 0);
}
