/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * draw.c - text output for EUpdate's window (EFTP's, from EMail). Text is kept in logical
 * order; lines containing Hebrew go through bidi_visual() and, when the
 * paragraph is right-to-left, are aligned to the right edge.
 */
#include <string.h>
#include "ui.h"
#include "colours.h"
#include "bidi.h"
#include "text.h"

short text_pen = 1;		/* the colour of text that isn't inverted */
static int cpu_fast = -1;	/* a 68020 or better: text_at's VDI way */

void clip_on(GRECT *r)
{
	short pxy[4];
	pxy[0] = r->x;
	pxy[1] = r->y;
	pxy[2] = r->x + r->w - 1;
	pxy[3] = r->y + r->h - 1;
	text_clip(vdi_h, pxy);	/* common's text.c knows the clip: its fast way */
}

/* Bitmaps the VDI copies to the screen must be in ST RAM: a blitter
   can't reach TT/Fast RAM, where the program itself is loaded when there
   is some (as ECal). One small block, taken the first time; ST RAM is
   all there is when Mxalloc is missing. */
static unsigned short st_fallback[256];
static unsigned short *st_buf;

void *st_ram(long n)
{
	if (!st_buf) {
		void *p = Mxalloc(sizeof(st_fallback), 0);
		st_buf = (long)p > 0 ? p : st_fallback;
	}
	return n <= (long)sizeof(st_fallback) ? st_buf : 0;
}

/* no clipping: the whole screen (the shared popup and About box) */
void clip_off(void)
{
	short pxy[4] = { 0, 0, 0, 0 };
	pxy[2] = scr_w - 1;
	pxy[3] = scr_h - 1;
	vs_clip(vdi_h, 0, pxy);
	text_noclip(vdi_h);
}

void fill(GRECT *r, short color)
{
	short pxy[4];
	if (r->w <= 0 || r->h <= 0)
		return;
	pxy[0] = r->x;
	pxy[1] = r->y;
	pxy[2] = r->x + r->w - 1;
	pxy[3] = r->y + r->h - 1;
	/* white and black on TOS's own screen by the CPU where it wins
	   (common's scr_fill where scr_cpu_wins(), a 68000: EFTP's way, a pane
	   of 15 rows 25 ms of an 8 MHz ST by the VDI); elsewhere vr_recfl */
	if ((color == 0 || color == 1) && scr_cpu_wins()) {
		scr_fill(vdi_h, pxy, color);
		return;
	}
	vsf_interior(vdi_h, 1);
	vsf_color(vdi_h, color);
	vsf_perimeter(vdi_h, 0);
	vswr_mode(vdi_h, 1);
	vr_recfl(vdi_h, pxy);
}

void hline(short x1, short x2, short y)
{
	short pxy[4];
	pxy[0] = x1;
	pxy[1] = y;
	pxy[2] = x2;
	pxy[3] = y;
	if ((pen[P_LINE] == 0 || pen[P_LINE] == 1) && scr_cpu_wins()) {
		scr_fill(vdi_h, pxy, pen[P_LINE]);	/* a row, by the CPU */
		return;
	}
	vswr_mode(vdi_h, 1);
	vsl_color(vdi_h, pen[P_LINE]);
	v_pline(vdi_h, 2, pxy);
}

short line_rtl(const char *s, long n)
{
	if (n > BIDI_MAX)
		n = BIDI_MAX;
	return bidi_has_rtl(s, (short)n) && bidi_is_rtl(s, (short)n);
}

/* Text is kept in the Atari character set, Hebrew at 0xC2-0xDC. Some
 * fonts (Israeli system fonts, many GDOS fonts) have the letters where
 * ISO-8859-8 or DOS 862 put them; Options > Font says which, and the
 * letters are moved there just before drawing. */
static const unsigned char heb_order[27] = {
	/* alef..nun (0xC2-0xCF) */ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 14, 16,
	/* samekh..tav (0xD0-0xD7) */ 17, 18, 20, 22, 23, 24, 25, 26,
	/* final nun, kaf, mem, pe, tsadi (0xD8-0xDC) */ 15, 10, 13, 19, 21
};

void heb_font_map(char *s, long n, short where)
{
	long i;
	unsigned char base = where == HEB_ISO ? 0xE0 : 0x80;
	if (where != HEB_ISO && where != HEB_DOS)
		return;
	for (i = 0; i < n; i++) {
		unsigned char c = (unsigned char)s[i];
		if (c >= 0xC2 && c <= 0xDC)
			s[i] = (char)(base + heb_order[c - 0xC2]);
	}
}

static int has_heb(const char *s, long n)
{
	long i;
	for (i = 0; i < n; i++)
		if ((unsigned char)s[i] >= 0xC2 && (unsigned char)s[i] <= 0xDC)
			return 1;
	return 0;
}

static int is_heb(unsigned char c)
{
	return c >= 0xC2 && c <= 0xDC;
}

/* a vector font: the Hebrew letters by the font's own indices (NVDI's
   map mode 0), or in the system font, one cell each; the rest as usual */
static void runs_at(short x, short y, const char *s, short n)
{
	short i = 0;
	while (i < n) {
		short j = i, heb = is_heb((unsigned char)s[i]);
		while (j < n && is_heb((unsigned char)s[j]) == heb && j - i < 120)
			j++;
		if (!heb) {
			v_gtext_n(vdi_h, x + i * cw, y, s + i, j - i);
		} else if (heb_mode == HM_UNICODE) {
			unsigned short w[120];
			short k;
			for (k = i; k < j; k++)
				w[k - i] = heb_idx[(unsigned char)s[k] - 0xC2];
			vst_map_mode(vdi_h, 0);
			v_gtext_w(vdi_h, x + i * cw, y, w, j - i);
			vst_map_mode(vdi_h, 1);
		} else {
			/* the system font, each letter centred in its cell */
			short keep_cw = cw, keep_ch = ch, dw, dh, k;
			char c[BIDI_MAX];
			vst_font(vdi_h, 1);
			vst_height(vdi_h, keep_ch >= 16 ? 13 : 6, &dw, &dh);
			vst_alignment(vdi_h, 0, 5);
			memcpy(c, s + i, j - i);
			heb_font_map(c, j - i, opt.hebfont);
			for (k = 0; k < j - i; k++)
				v_gtext_n(vdi_h, x + (i + k) * keep_cw + (keep_cw - dw) / 2,
					  y + (keep_ch - dh) / 2, c + k, 1);
			font_reselect();
			cw = keep_cw;
			ch = keep_ch;
		}
		i = j;
	}
}

void text_at(short x, short y, const char *s, long n, short cols, short flags)
{
	char vis[BIDI_MAX];
	const char *out = s;
	short i;
	int plain;
	if (cols <= 0)
		return;
	if (n > cols)
		n = cols;
	if (n > BIDI_MAX)
		n = BIDI_MAX;
	if (n <= 0)
		return;
	/* text starts on a byte, the nearest, when the font's cells are 8 or
	   16 wide: the VDI's fast way (EmuTOS on a stock Falcon in 16 colours
	   took 7 ms for 14 letters a pixel off a byte, 2.1 ms on one) */
	if (!(cw & 7))
		x = (x + 3) & ~7;
	if (bidi_has_rtl(s, (short)n)) {
		short rtl = (flags & TX_LTR) ? 0 : bidi_is_rtl(s, (short)n);
		bidi_visual(s, (short)n, rtl, vis);
		out = vis;
		if (rtl && (flags & TX_RIGHT))
			x += (cols - (short)n) * cw;
	}
	if (heb_mode != HM_MAP && has_heb(out, n)) {
		vswr_mode(vdi_h, 2);
		vst_color(vdi_h, (flags & TX_INVERSE) ? 0 : text_pen);
		vst_effects(vdi_h, (flags & TX_BOLD) ? 1 : (flags & TX_LIGHT) ? 2 : 0);
		runs_at(x, y, out, (short)n);
		if (flags & (TX_BOLD | TX_LIGHT))
			vst_effects(vdi_h, 0);
		return;
	}
	if (opt.hebfont != HEB_ATARI && has_heb(out, n)) {
		if (out != vis)
			memcpy(vis, out, n);
		out = vis;
		heb_font_map(vis, n, opt.hebfont);
	}
	/* EFTP's way (the guidelines' Speed): no VDI effects, whose bold and
	   light cost an 8 MHz ST several times plain text. Light: the dim pen
	   in colour; in black and white the text, then every other dot taken
	   away with a fill, as the effect does. Bold: the run struck again a
	   pixel to the right (text_fx where it can). Plain black on white goes
	   straight into TOS's screen (common's text_plain), the rest by the VDI
	   without its slow clipped way (text_n) */
	/* a 68020 or better: 2.16's way, whose VDI is as fast as the CPU's
	   (the ST's way below cost Falcon-4:256 with NVDI 5-35 ms a row),
	   but bold struck again (text_bold_strike): NVDI's bold widens the
	   letters out of their cells. By the _CPU cookie, as text.c's
	   scr_cpu_wins(), which is true only after text_plain's first draw */
	if (cpu_fast < 0)
		cpu_fast = get_cookie(0x5F435055L) >= 20;	/* '_CPU' */
	if (cpu_fast) {
		vswr_mode(vdi_h, (flags & TX_ON_WHITE) && !(flags & TX_INVERSE) ? 1 : 2);
		vst_color(vdi_h, (flags & TX_INVERSE) ? 0 : text_pen);
		if (flags & TX_LIGHT)
			vst_effects(vdi_h, 2);
		for (i = 0; i < n; i += 120) {
			short k = n - i > 120 ? 120 : (short)(n - i);
			text_n(vdi_h, x + i * cw, y, out + i, k);
		}
		if (flags & TX_LIGHT)
			vst_effects(vdi_h, 0);
		if (flags & TX_BOLD)
			text_bold_strike(vdi_h, x, y, out, n);
		return;
	}
	plain = (flags & TX_ON_WHITE) && text_pen == 1 && !(flags & TX_INVERSE) && !((flags & TX_LIGHT) && colour);
	vswr_mode(vdi_h, plain ? 1 : 2);
	vst_color(vdi_h, (flags & TX_INVERSE) ? 0 : (flags & TX_LIGHT) && colour ? pen[P_DIM] : text_pen);
	if (plain)
		text_plain(vdi_h, x, y, out, n);
	else
		for (i = 0; i < n; i += 120) {
			short k = n - i > 120 ? 120 : (short)(n - i);
			text_n(vdi_h, x + i * cw, y, out + i, k);
		}
	if (flags & TX_BOLD) {
		if (plain && text_fx_fast(1, 1))
			text_fx(vdi_h, x, y, out, n, 1, 1);
		else
			text_bold_strike(vdi_h, x, y, out, n);
		vswr_mode(vdi_h, 2);
	}
	if ((flags & TX_LIGHT) && !colour) {
		short p[4];
		p[0] = x;
		p[1] = y;
		p[2] = x + (short)n * cw - 1;
		p[3] = y + ch - 1;
		vswr_mode(vdi_h, 2);
		vsf_interior(vdi_h, 2);		/* a pattern: every other dot */
		vsf_style(vdi_h, 4);
		vsf_color(vdi_h, (flags & TX_INVERSE) ? 1 : 0);
		vsf_perimeter(vdi_h, 0);
		v_bar(vdi_h, p);
		vsf_interior(vdi_h, 1);
	}
}

/* ---------------- lines and frames ---------------- */

void line_col(short x1, short y1, short x2, short y2, short color)
{
	short p[4];
	p[0] = x1;
	p[1] = y1;
	p[2] = x2;
	p[3] = y2;
	vswr_mode(vdi_h, 1);
	vsl_color(vdi_h, color);
	v_pline(vdi_h, 2, p);
}

void frame(GRECT *r, short color)
{
	short p[10];
	p[0] = p[6] = p[8] = r->x;
	p[1] = p[3] = p[9] = r->y;
	p[2] = p[4] = r->x + r->w - 1;
	p[5] = p[7] = r->y + r->h - 1;
	if ((color == 0 || color == 1) && scr_cpu_wins()) {
		/* its four sides by the CPU (a 68000: the VDI's lines cost an 8 MHz
		   ST some 2 ms a frame) */
		short q[4];
		q[0] = p[0]; q[1] = p[1]; q[2] = p[2]; q[3] = p[1];
		scr_fill(vdi_h, q, color);
		q[1] = q[3] = p[5];
		scr_fill(vdi_h, q, color);
		q[1] = p[1]; q[2] = p[0];
		scr_fill(vdi_h, q, color);
		q[0] = q[2] = p[2];
		scr_fill(vdi_h, q, color);
		return;
	}
	vswr_mode(vdi_h, 1);
	vsl_color(vdi_h, color);
	v_pline(vdi_h, 5, p);
}
