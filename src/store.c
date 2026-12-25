/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * store.c - EUPDATE.INF: settings and repositories (see store.h). The
 * format and the way it is read and written are EFTP's and EMail's.
 */
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include <ctype.h>
#include <strings.h>
#include "plat.h"
#include "store.h"
#include "secret.h"
#include "ctime.h"
#include "util.h"
#include "conn.h"
#include "tls.h"
#include "tlsovl.h"

OPTIONS opt;
REPO *repos[MAXREPO];
short nrepos;
int store_lost_token;
int store_first;

static char inf_path[220];
/* the 6.1 rule (decided 12 Nov 2026): EUPDATE.INF is written only when
   something in it changed. The text last read or written is kept to
   compare with (EUpdate writes the same text for the same settings); and the token as it was
   sealed, since a new seal has a new nonce: the same token, the same
   text */
static char *inf_last;
static long inf_last_len;
static char token_kept[sizeof(opt.token)], sealed_kept[300];
static int color_seen;		/* COLOR= read: COLOUR= (the old spelling) no longer counts */
static void inf_text(SBUF *b);
static void inf_keep(SBUF *b);

static void defaults(void)
{
	memset(&opt, 0, sizeof(opt));
	opt.check = CHECK_START;
	opt.hours = 24;
	opt.shorten = 1;
	opt.colour = 1;
	opt.dsp = 1;
	opt.falcon = -1;
	opt.gateport = 8680;
	opt.font_id = 1;
	str_copy(opt.api, "https://api.github.com", sizeof(opt.api));
}

long store_now(void)
{
	PFTIME t;
	pf_now(&t);
	return ct_make(t.year, t.mon, t.day, t.hour, t.min);
}

/* ---------------- the list ---------------- */

REPO *repo_find(const char *full)
{
	short i;
	for (i = 0; i < nrepos; i++)
		if (!strcasecmp(repos[i]->full, full))
			return repos[i];
	return 0;
}

REPO *repo_add(const char *full)
{
	REPO *r;
	if (nrepos >= MAXREPO || repo_find(full))
		return 0;
	r = calloc(1, sizeof(REPO));
	if (!r)
		return 0;
	str_copy(r->full, full, sizeof(r->full));
	r->unzip = 1;
	repos[nrepos++] = r;
	return r;
}

void repo_delete(REPO *r)
{
	short i, j;
	for (i = 0; i < nrepos; i++)
		if (repos[i] == r) {
			for (j = i; j < nrepos - 1; j++)
				repos[j] = repos[j + 1];
			nrepos--;
			free(r);
			return;
		}
}

int repo_current(const REPO *r)
{
	return r->have[0] && r->latest[0] && !strcmp(r->have, r->latest);
}

/* ---------------- reading ---------------- */

static void set_repo(REPO *r, const char *k, const char *v)
{
	if (!strcmp(k, "folder")) str_copy(r->folder, v, sizeof(r->folder));
	else if (!strcmp(k, "files")) str_copy(r->files, v, sizeof(r->files));
	else if (!strcmp(k, "unzip")) r->unzip = (short)(atoi(v) != 0);
	else if (!strcmp(k, "rule")) {
		/* "names;folder", one line a rule */
		const char *semi = strchr(v, ';');
		short i;
		for (i = 0; i < NRULE && r->rule[i].names[0]; i++)
			;
		if (semi && semi > v && semi[1] && i < NRULE) {
			long n = semi - v < (long)sizeof(r->rule[i].names) ? semi - v : (long)sizeof(r->rule[i].names) - 1;
			memcpy(r->rule[i].names, v, n);
			r->rule[i].names[n] = 0;
			str_copy(r->rule[i].folder, semi + 1, sizeof(r->rule[i].folder));
		}
	}
	else if (!strcmp(k, "have")) str_copy(r->have, v, sizeof(r->have));
	else if (!strcmp(k, "havedate")) str_copy(r->have_date, v, sizeof(r->have_date));
	else if (!strcmp(k, "latest")) str_copy(r->latest, v, sizeof(r->latest));
	else if (!strcmp(k, "latestdate")) str_copy(r->latest_date, v, sizeof(r->latest_date));
}

/* "a,b,c,d" -> up to n shorts */
static void shorts(const char *v, short *out, int n)
{
	int i;
	for (i = 0; i < n; i++) {
		char *e;
		out[i] = (short)strtol(v, &e, 10);
		if (*e != ',')
			break;
		v = e + 1;
	}
}

/* WINDOW= or PANES= read already: an old MAIN= or PANE= after it is
   not taken (D44) */
static int had_window, had_panes;

static void set_opt(const char *k, const char *v)
{
	short n = (short)atoi(v);
	if (!strcmp(k, "check")) opt.check = n >= CHECK_NEVER && n <= CHECK_EVERY ? n : CHECK_START;
	else if (!strcmp(k, "hours")) opt.hours = n < 1 ? 1 : n > 168 ? 168 : n;
	else if (!strcmp(k, "fetch")) opt.fetch = n != 0;
	else if (!strcmp(k, "lastcheck")) opt.last_check = atol(v);
	else if (!strcmp(k, "shorten")) opt.shorten = n != 0;
	else if (!strcmp(k, "token")) {
		if (!secret_decode(v, opt.token, sizeof(opt.token))) {
			opt.token[0] = 0;
			store_lost_token = 1;
		} else if (strlen(v) < sizeof(sealed_kept)) {
			str_copy(token_kept, opt.token, sizeof(token_kept));
			str_copy(sealed_kept, v, sizeof(sealed_kept));
		}
	}
	else if (!strcmp(k, "apibase")) {
		if (!strncasecmp(v, "https://", 8) || !strncasecmp(v, "http://", 7))
			str_copy(opt.api, v, sizeof(opt.api));
	}
	else if (!strcmp(k, "log")) opt.log = n != 0;
	else if (!strcmp(k, "natfeats")) opt.natfeats = n != 0;
	else if (!strcmp(k, "color")) {
		opt.colour = n != 0;
		color_seen = 1;
	}
	else if (!strcmp(k, "colour")) {	/* the old spelling (25 Dec 2026): read, never written; COLOR wins */
		if (!color_seen)
			opt.colour = n != 0;
	}
	else if (!strcmp(k, "dsp")) opt.dsp = n != 0;
	else if (!strcmp(k, "falcon")) opt.falcon = n != 0;
	else if (!strcmp(k, "gate")) str_copy(opt.gate, v, sizeof(opt.gate));
	else if (!strcmp(k, "gateport")) {
		long port = atol(v);
		opt.gateport = port > 0 && port < 65536L ? (unsigned short)port : 8680;
	}
	else if (!strcmp(k, "window")) {	/* the family's key (D43) */
		shorts(v, &opt.main_x, 4);
		had_window = 1;
	} else if (!strcmp(k, "main")) {	/* 2.02's: read once, WINDOW= wins (D44) */
		if (!had_window)
			shorts(v, &opt.main_x, 4);
	}
	else if (!strcmp(k, "panes")) {	/* the family's key (D43) */
		opt.pane_h = n;
		had_panes = 1;
	} else if (!strcmp(k, "pane")) {	/* 2.03's: read once, PANES= wins (D44) */
		if (!had_panes)
			opt.pane_h = n;
	}
	else if (!strcmp(k, "font")) {
		const char *c = strrchr(v, ',');
		if (*v >= '0' && *v <= '9') {	/* 2.02's FONT=id,pt: read once (D44) */
			shorts(v, &opt.font_id, 2);
			opt.font_name[0] = 0;
		} else if (c && c > v && (size_t)(c - v) < sizeof(opt.font_name)) {
			/* FONT=name,points (D43): the id is found by name when the fonts are loaded */
			memcpy(opt.font_name, v, (size_t)(c - v));
			opt.font_name[c - v] = 0;
			opt.font_pt = (short)atoi(c + 1);
			opt.font_id = strcmp(opt.font_name, "System") ? 0 : 1;
		}
	}
	else if (!strcmp(k, "hebfont")) opt.hebfont = n >= 0 && n <= 2 ? n : 0;
	else if (!strcmp(k, "folder")) str_copy(opt.folder, v, sizeof(opt.folder));
}

int store_init(const char *workdir)
{
	char *buf, *line, *next, kf[220];
	long len = 0;
	REPO *cur = 0;
	short in_opts = 0, first = 0, j;

	defaults();
	had_window = had_panes = 0;
	token_kept[0] = sealed_kept[0] = 0;
	color_seen = 0;
	free(inf_last);
	inf_last = 0;
	str_copy(opt.workdir, workdir, sizeof(opt.workdir));
	path_join(inf_path, sizeof(inf_path), workdir, "eupdate.inf");
	path_join(kf, sizeof(kf), workdir, "eupdate.key");
	secret_init(kf);
	store_lost_token = 0;
	/* TLS: the root certificates and the random seed next to EUPDATE.PRG */
	path_join(conn_cacert, sizeof(conn_cacert), workdir, "cacert.pem");
	path_join(tls_roots_cache, sizeof(tls_roots_cache), workdir, "roots.dat");
	path_join(tls_seed_path, sizeof(tls_seed_path), workdir, "seed.dat");
	/* the certificates' signatures already checked (RSA and ECDSA): the
	   next start doesn't check GitHub's chain again */
	path_join(tls_sigs_path, sizeof(tls_sigs_path), workdir, "sigs.dat");
	/* the TLS itself, the family's TLS.OVL (the guidelines 7.4). Every
	   name of EUpdate's own files is in lowercase (6.6): on MiNT's ext2
	   the case is part of the name */
	path_join(tls_ovl_path, sizeof(tls_ovl_path), workdir, "tls.ovl");
	buf = pf_load(inf_path, &len);
	if (buf && (inf_last = malloc(len + 1)) != 0) {
		/* the file as read, to compare with (6.1): EUpdate writes the same
		   text for the same settings, so a save with nothing changed
		   matches it byte for byte; a file in an older form (2.03's PANE=)
		   is written once in the new one. Kept, not built here: building
		   the text cost the start 65 ms on a stock Falcon */
		memcpy(inf_last, buf, len);
		inf_last_len = len;
	}
	if (!buf) {
		/* a first start: the AERA programs to follow, from DEFAULTS.INF
		   beside EUPDATE.PRG (EUpdate's own folder is ".") */
		path_join(kf, sizeof(kf), workdir, "defaults.inf");
		buf = pf_load(kf, 0);
		first = 1;
		store_first = 1;
		if (!buf)
			return 0;
	}
	for (line = buf; line && *line; line = next) {
		char *eq, *k, *key, *val, *sc;
		long i;
		next = strchr(line, '\n');
		if (next)
			*next++ = 0;
		k = str_trim(line);
		if (*k == ';' || !*k)
			continue;
		if (*k == '[') {
			in_opts = !strncasecmp(k, "[options]", 9);
			cur = 0;
			continue;
		}
		eq = strchr(k, '=');
		if (!eq)
			continue;
		*eq = 0;
		key = str_trim(k);
		val = eq + 1;
		for (i = 0; key[i]; i++)	/* names in any case */
			key[i] = (char)tolower((unsigned char)key[i]);
		if ((sc = strstr(val, " ;")) != 0)	/* "value ; a note" */
			*sc = 0;
		val = str_trim(val);
		if (!strcmp(key, "repo")) {	/* a [REPO] part begins with its name */
			cur = repo_add(val);
			in_opts = 0;
		} else if (cur) {
			set_repo(cur, key, val);
		} else if (in_opts) {
			set_opt(key, val);
		}
	}
	free(buf);
	for (j = 0; first && j < nrepos; j++)
		if (!strcmp(repos[j]->folder, ".")) {
			char *f = repos[j]->folder;
			long n;
			str_copy(f, workdir, sizeof(repos[j]->folder));
			n = (long)strlen(f);
			if (n > 3 && f[n - 1] == PF_SEP)
				f[n - 1] = 0;	/* C:\EUPDATE\ -> C:\EUPDATE */
			else if (n == 2 && f[1] == ':')
				path_join(f, sizeof(repos[j]->folder), workdir, "");	/* C: -> C:\ */
		}
	return nrepos;
}

/* ---------------- writing ----------------
 * EUPDATE.INF explains itself: every setting is a ';' line saying what
 * it is, then the setting in capitals, then an empty line (guidelines
 * 6.1), so each reads as its own paragraph. */
static void put_str(SBUF *b, const char *note, const char *key, const char *val)
{
	/* appended, not through sb_printf: its vsnprintf, some 200 times,
	   cost the start 95 ms on a stock Falcon once the text was also
	   built there (6.1's compare) */
	if (note) {
		sb_add(b, "; ", 2);
		sb_adds(b, note);
		sb_add(b, "\r\n", 2);
	}
	sb_adds(b, key);
	sb_addc(b, '=');
	sb_adds(b, val);
	sb_add(b, "\r\n\r\n", 4);
}

static void put_fmt(SBUF *b, const char *note, const char *key, const char *fmt, ...)
{
	char val[80];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(val, sizeof(val), fmt, ap);
	va_end(ap);
	put_str(b, note, key, val);
}

/* EUPDATE.INF's text for the settings as they are now */
static void inf_text(SBUF *b0)
{
	SBUF b = *b0;
	short i;
	char sealed[300];
	sb_adds(&b, "; EUpdate settings, written by EUPDATE.PRG. Lines starting with ; are notes.\r\n"
		    "; Most of these are set in Options > Settings; see EUPDATE.HYP (Help).\r\n"
		    "; 1 means on, 0 means off.\r\n\r\n[OPTIONS]\r\n");
	put_fmt(&b, "check for new releases: 0 only when asked, 1 when EUpdate starts, 2 at the start "
		    "and every HOURS while it runs", "CHECK", "%d", opt.check);
	put_fmt(&b, "the hours between checks (1-168)", "HOURS", "%d", opt.hours);
	put_fmt(&b, "1 = a check downloads what is new; 0 = it only says so", "FETCH", "%d", opt.fetch);
	put_fmt(&b, "the last check, in minutes since 1970 by this Atari's clock", "LASTCHECK", "%ld",
		opt.last_check);
	put_fmt(&b, "1 = long names are shortened to 8+3 for TOS (EFTP-1.45.zip -> EFTP-1_4.ZIP); "
		    "0 = kept (MiNT, MagiC)", "SHORTEN", "%d", opt.shorten);
	if (sealed_kept[0] && !strcmp(opt.token, token_kept)) {
		str_copy(sealed, sealed_kept, sizeof(sealed));	/* the same seal */
	} else {
		secret_encode(opt.token, sealed, sizeof(sealed));
		if (opt.token[0] && strlen(sealed) < sizeof(sealed_kept)) {
			str_copy(token_kept, opt.token, sizeof(token_kept));
			str_copy(sealed_kept, sealed, sizeof(sealed_kept));
		} else {
			sealed_kept[0] = 0;
		}
	}
	put_str(&b, "a GitHub token, encrypted with EUPDATE.KEY: more questions an hour (Settings)",
		"TOKEN", sealed);
	put_str(&b, "GitHub's API: https://api.github.com, or a GitHub Enterprise server's https://HOST/api/v3",
		"APIBASE", opt.api);
	put_fmt(&b, "1 = write the conversation with GitHub to EUPDATE.LOG (the token hidden)", "LOG", "%d",
		opt.log);
	if (opt.natfeats)	/* (a test rig's: only where it was read) */
		put_fmt(&b, "1 = the emulator's console (the test rigs')", "NATFEATS", "%d", 1);
	if (opt.falcon >= 0)
		put_fmt(&b, "1 = Direct connection: TLS on this Atari (68020 or better, TLS.OVL); 0 = through "
			    "the Gateway", "FALCON", "%d", opt.falcon);
	put_str(&b, "the Gateway's address (its update service), for an Atari without a Direct connection",
		"GATE", opt.gate);
	put_fmt(&b, "the Gateway's port for EUpdate", "GATEPORT", "%u", opt.gateport);
	put_fmt(&b, "1 = colors on screens with 16 or more", "COLOR", "%d", opt.colour);
	put_fmt(&b, "1 = the DSP does the sums of the secure connections; 0 = the 68030 does", "DSP", "%d",
		opt.dsp);
	put_fmt(&b, "the window: x,y,width,height in pixels; 0,0,0,0 = let EUpdate place it", "WINDOW",
		"%d,%d,%d,%d", opt.main_x, opt.main_y, opt.main_w, opt.main_h);
	put_fmt(&b, "the repositories pane's height, in pixels", "PANES", "%d", opt.pane_h);
	put_fmt(&b, "text font: its name (System = the system font), size (system font: 0, 8 small, 16 large)",
		"FONT", "%s,%d", opt.font_name[0] ? opt.font_name : "System", opt.font_pt);
	put_fmt(&b, "where a bitmap font keeps its Hebrew letters: 0 = Atari places, 1 = ISO-8859-8, "
		    "2 = DOS 862", "HEBFONT", "%d", opt.hebfont);
	put_str(&b, "the folder chosen last", "FOLDER", opt.folder);
	for (i = 0; i < nrepos; i++) {
		REPO *p = repos[i];
		if (!i)
			sb_adds(&b, "; one [REPO] part per repository followed, up to 64\r\n\r\n");
		sb_adds(&b, "[REPO]\r\n");
		put_str(&b, i ? 0 : "owner/name on GitHub", "REPO", p->full);
		put_str(&b, i ? 0 : "where its files go", "FOLDER", p->folder);
		put_str(&b, i ? 0 : "which files: empty = the .zip if there is one, else all; or names with "
			    "* and ?, as *.PRG,*.HYP", "FILES", p->files);
		put_fmt(&b, i ? 0 : "1 = a .zip is unpacked into the folder", "UNZIP", "%d", p->unzip);
		{
			short k;
			for (k = 0; k < NRULE; k++)
				if (p->rule[k].names[0]) {
					char v[170];
					snprintf(v, sizeof(v), "%s;%s", p->rule[k].names, p->rule[k].folder);
					put_str(&b, i || k ? 0 : "files that go elsewhere: names;folder, or names;- to leave "
						    "them out (the first that names a file wins)", "RULE", v);
				}
		}
		put_str(&b, i ? 0 : "the release downloaded last, and when", "HAVE", p->have);
		put_str(&b, 0, "HAVEDATE", p->have_date);
		put_str(&b, i ? 0 : "the latest release at the last check, and when GitHub published it",
			"LATEST", p->latest);
		put_str(&b, 0, "LATESTDATE", p->latest_date);
	}
	*b0 = b;
}

/* the text as read: what a store_save with nothing changed would write */
static void inf_keep(SBUF *b)
{
	free(inf_last);
	inf_last = b->s;
	inf_last_len = b->s ? b->len : 0;
	b->s = 0;
}

int store_save(void)
{
	SBUF b;
	int r;
	sb_init(&b);
	inf_text(&b);
	if (!b.s)
		return -1;
	if (inf_last && inf_last_len == b.len && !memcmp(inf_last, b.s, b.len)) {
		sb_free(&b);		/* nothing changed: the file isn't touched (6.1) */
		return 0;
	}
	r = pf_save(inf_path, b.s, b.len);
	if (!r)
		inf_keep(&b);
	sb_free(&b);
	return r;
}
