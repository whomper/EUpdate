/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * gh.c - GitHub's REST API for EUpdate (see gh.h), on http.c and json.c.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "http.h"
#include "json.h"
#include "charset.h"
#include "gh.h"
#include "plat.h"
#include "conn.h"

char gh_base[64] = "https://api.github.com";
char gh_token[100];
long gh_rate_left = -1;

/* what an answer may hold: a search's thirty repositories with their
   owners and links are about 150 KB, unpacked */
#define MAXANSWER (1024L * 1024)

int gh_valid_full(const char *full)
{
	const char *s = full, *slash = strchr(full, '/');
	long n;
	if (!slash || slash == full || slash - full > 39 || strchr(slash + 1, '/'))
		return 0;
	for (; s < slash; s++)
		if (!isalnum((unsigned char)*s) && *s != '-')
			return 0;
	n = (long)strlen(slash + 1);
	if (n < 1 || n > 100 || !strcmp(slash + 1, ".") || !strcmp(slash + 1, ".."))
		return 0;
	for (s = slash + 1; *s; s++)
		if (!isalnum((unsigned char)*s) && *s != '-' && *s != '_' && *s != '.')
			return 0;
	return 1;
}

/* the API's host name, for the token: it goes nowhere else */
static const char *api_host(void)
{
	static char host[64];
	const char *s = strstr(gh_base, "://"), *e;
	s = s ? s + 3 : gh_base;
	e = s + strcspn(s, ":/");
	snprintf(host, sizeof(host), "%.*s", (int)(e - s), s);
	return host;
}

/* the "message" of an error's JSON, for the alert */
static void message_of(const SBUF *b, char *out, int size)
{
	JSON js;
	char key[16];
	out[0] = 0;
	json_init(&js, b->s, b->len);
	if (json_object(&js))
		while (json_key(&js, key, sizeof(key))) {
			if (!strcmp(key, "message"))
				json_string(&js, out, size);
			else
				json_skip(&js);
		}
}

/* GET gh_base + path into body: GitHub's status, or -1 with err */
static int ask(const char *path, int flags, SBUF *body, long max, char *err, int errlen)
{
	char url[400], auth[120];
	HTTPRESP rs;
	snprintf(url, sizeof(url), "%s%s", gh_base, path);
	snprintf(auth, sizeof(auth), "Bearer %s", gh_token);
	if (!http_get(url, flags, gh_token[0] ? auth : 0, api_host(), body, max, &rs, err, errlen))
		return -1;
	if (rs.rate_left >= 0)
		gh_rate_left = rs.rate_left;
	if (rs.status == 200 || rs.status == 404)
		return rs.status;
	if (rs.status == 401) {
		str_copy(err, "GitHub didn't take the token: check it in Settings, or leave it empty", errlen);
	} else if ((rs.status == 403 || rs.status == 429) && rs.rate_left == 0) {
		str_copy(err, gh_token[0] ? "GitHub's limit for this hour is reached: try again later" :
			 "GitHub's limit is reached (60 an hour, 10 searches a minute): try again later, "
			 "or give EUpdate a token in Settings", errlen);
	} else if (http_gate[0] && body->s && !strncmp(body->s, "updategate: ", 12)) {
		/* the Gateway's own answer, not GitHub's: its line, as it says it */
		long n = (long)strcspn(body->s + 12, "\r\n");
		snprintf(err, errlen, "The Gateway: %.*s", (int)(n < 100 ? n : 100), body->s + 12);
	} else {
		char m[100];
		message_of(body, m, sizeof(m));
		snprintf(err, errlen, "GitHub answered %d%s%s", rs.status, m[0] ? ": " : "", m);
	}
	return -1;
}

/* text for a query: UTF-8, %-escaped, spaces as '+' */
static void query_text(const char *atari, char *out, int size)
{
	long n = 0, i, len;
	char *u = atari_to_utf8(atari, (long)strlen(atari), &len);
	out[0] = 0;
	if (!u)
		return;
	for (i = 0; i < len && n < size - 4; i++) {
		unsigned char c = (unsigned char)u[i];
		if (isalnum(c) || c == '-' || c == '_' || c == '.')
			out[n++] = (char)c;
		else if (c == ' ')
			out[n++] = '+';
		else
			n += snprintf(out + n, size - n, "%%%02X", c);
	}
	out[n] = 0;
	free(u);
}

static void repo_from(JSON *js, GHREPO *r)
{
	char key[24], date[24];
	memset(r, 0, sizeof(*r));
	if (!json_object(js))
		return;
	while (json_key(js, key, sizeof(key))) {
		if (!strcmp(key, "full_name"))
			json_string(js, r->full, sizeof(r->full));
		else if (!strcmp(key, "description"))
			json_string(js, r->desc, sizeof(r->desc));
		else if (!strcmp(key, "stargazers_count"))
			r->stars = json_long(js, 0);
		else if (!strcmp(key, "pushed_at")) {
			json_string(js, date, sizeof(date));
			str_copy(r->pushed, date, sizeof(r->pushed));
		} else if (!strcmp(key, "fork"))
			r->fork = (short)json_bool(js);
		else if (!strcmp(key, "archived"))
			r->archived = (short)json_bool(js);
		else
			json_skip(js);
	}
}

/* an array of repositories; those whose names aren't proper are left out */
static int repo_list(JSON *js, GHREPO *out, int max)
{
	int n = 0;
	if (!json_array(js))
		return 0;
	while (json_next(js)) {
		GHREPO r;
		repo_from(js, &r);
		if (n < max && gh_valid_full(r.full))
			out[n++] = r;
	}
	return n;
}

/* a search's answer: total_count, and its items with each */
static int search(const char *what, const char *text, void *out, int max, long *total,
		  int (*items)(JSON *js, void *out, int max), char *err, int errlen)
{
	char q[200], path[300], key[24];
	SBUF b;
	JSON js;
	int n = 0, st;
	*total = 0;
	query_text(text, q, sizeof(q));
	if (!q[0]) {
		str_copy(err, "Type something to look for", errlen);
		return -1;
	}
	snprintf(path, sizeof(path), "/search/%s?q=%s%s&per_page=30", what, q,
		 !strcmp(what, "repositories") ? "+in:name&sort=stars" : "");
	sb_init(&b);
	st = ask(path, HTTP_GZIP, &b, MAXANSWER, err, errlen);
	if (st == 404) {
		str_copy(err, "GitHub can't search there", errlen);
		st = -1;
	}
	if (st < 0) {
		sb_free(&b);
		return -1;
	}
	json_init(&js, b.s, b.len);
	if (json_object(&js))
		while (json_key(&js, key, sizeof(key))) {
			if (!strcmp(key, "total_count"))
				*total = json_long(&js, 0);
			else if (!strcmp(key, "items"))
				n = items(&js, out, max);
			else
				json_skip(&js);
		}
	sb_free(&b);
	if (js.err) {
		str_copy(err, "GitHub's answer didn't make sense", errlen);
		return -1;
	}
	return n;
}

static int repo_items(JSON *js, void *out, int max)
{
	return repo_list(js, out, max);
}

static int owner_items(JSON *js, void *out, int max)
{
	GHUSER *u = out;
	int n = 0;
	char key[16], type[16];
	if (!json_array(js))
		return 0;
	while (json_next(js)) {
		GHUSER one;
		memset(&one, 0, sizeof(one));
		if (json_object(js))
			while (json_key(js, key, sizeof(key))) {
				if (!strcmp(key, "login")) {
					json_string(js, one.login, sizeof(one.login));
				} else if (!strcmp(key, "type")) {
					json_string(js, type, sizeof(type));
					one.org = !strcmp(type, "Organization");
				} else {
					json_skip(js);
				}
			}
		if (n < max && one.login[0])
			u[n++] = one;
	}
	return n;
}

int gh_find_repos(const char *text, GHREPO *out, int max, long *total, char *err, int errlen)
{
	return search("repositories", text, out, max, total, repo_items, err, errlen);
}

int gh_find_owners(const char *text, GHUSER *out, int max, long *total, char *err, int errlen)
{
	return search("users", text, out, max, total, owner_items, err, errlen);
}

int gh_owner_repos(const char *login, GHREPO *out, int max, char *err, int errlen)
{
	char path[120], q[100];
	SBUF b;
	JSON js;
	int n, st;
	query_text(login, q, sizeof(q));
	snprintf(path, sizeof(path), "/users/%s/repos?sort=pushed&per_page=100", q);
	sb_init(&b);
	st = ask(path, HTTP_GZIP, &b, MAXANSWER, err, errlen);
	if (st == 404) {
		snprintf(err, errlen, "GitHub has no one called %s", login);
		st = -1;
	}
	if (st < 0) {
		sb_free(&b);
		return -1;
	}
	json_init(&js, b.s, b.len);
	n = repo_list(&js, out, max);
	sb_free(&b);
	if (js.err) {
		str_copy(err, "GitHub's answer didn't make sense", errlen);
		return -1;
	}
	return n;
}

static void asset_from(JSON *js, GHASSET *a)
{
	char key[16];
	memset(a, 0, sizeof(*a));
	if (json_object(js))
		while (json_key(js, key, sizeof(key))) {
			if (!strcmp(key, "id"))
				a->id = json_long(js, 0);
			else if (!strcmp(key, "name"))
				json_string(js, a->name, sizeof(a->name));
			else if (!strcmp(key, "size"))
				a->size = json_long(js, -1);
			else
				json_skip(js);
		}
}

/* one release's object into rel; *skip: a draft, or a pre-release when
   pre is 0 */
static void rel_from(JSON *js, GHREL *rel, int pre, int *skip)
{
	char key[24], date[24];
	memset(rel, 0, sizeof(*rel));
	*skip = 0;
	if (!json_object(js)) {
		json_skip(js);
		*skip = 1;
		return;
	}
	while (json_key(js, key, sizeof(key))) {
		if (!strcmp(key, "tag_name"))
			json_string(js, rel->tag, sizeof(rel->tag));
		else if (!strcmp(key, "name"))
			json_string(js, rel->name, sizeof(rel->name));
		else if (!strcmp(key, "published_at")) {
			json_string(js, date, sizeof(date));
			str_copy(rel->date, date, sizeof(rel->date));
		} else if (!strcmp(key, "draft"))
			*skip |= json_bool(js);
		else if (!strcmp(key, "prerelease"))
			*skip |= json_bool(js) && !pre;
		else if (!strcmp(key, "assets") && json_array(js)) {
			while (json_next(js)) {
				GHASSET a;
				asset_from(js, &a);
				if (rel->nasset < GH_MAXASSET && a.id > 0 && a.name[0] && a.size >= 0)
					rel->asset[rel->nasset++] = a;
			}
		} else {
			json_skip(js);
		}
	}
}

/* a tag's or a release's version against another's: < 0, 0, > 0; the
   digits as numbers, a pre-release (1.0-beta) before its release (1.0) */
int gh_vercmp(const char *a, const char *b)
{
	while (*a && !isdigit((unsigned char)*a))
		a++;
	while (*b && !isdigit((unsigned char)*b))
		b++;
	while (*a || *b) {
		if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b)) {
			long x = strtol(a, (char **)&a, 10), y = strtol(b, (char **)&b, 10);
			if (x != y)
				return x < y ? -1 : 1;
		} else if (*a == '.' && *b == '.') {
			a++, b++;
		} else if (!*a || !*b) {
			/* one ends: a suffix after a dash is a pre-release (older),
			   anything else more of the version (newer) */
			const char *rest = *a ? a : b;
			int older = *rest == '-' || *rest == '~' || isalpha((unsigned char)*rest);
			return (*a ? -1 : 1) * (older ? 1 : -1);
		} else if (*a == '.' || *b == '.') {
			/* 1.0.1 against 1.0-beta: the one going on with digits is newer */
			return *a == '.' ? 1 : -1;
		} else {
			int c = tolower((unsigned char)*a) - tolower((unsigned char)*b);
			if (c)
				return c;
			a++, b++;
		}
	}
	return 0;
}

/* the newest of its releases, pre-releases too (releases/latest leaves
   them out: a repository with only those has "no release"): 1, 0 none */
static int newest_release(const char *full, GHREL *rel, char *err, int errlen)
{
	char path[160];
	SBUF b;
	JSON js;
	int st, found = 0;
	snprintf(path, sizeof(path), "/repos/%s/releases?per_page=10", full);
	sb_init(&b);
	st = ask(path, HTTP_GZIP, &b, MAXANSWER, err, errlen);
	if (st != 200) {
		sb_free(&b);
		return st == 404 ? 0 : -1;
	}
	json_init(&js, b.s, b.len);
	if (json_array(&js))
		while (json_next(&js)) {
			GHREL one;
			int skip;
			rel_from(&js, &one, 1, &skip);
			if (!skip && one.tag[0] && !found) {
				*rel = one;
				found = 1;
			}
		}
	sb_free(&b);
	if (js.err) {
		str_copy(err, "GitHub's answer didn't make sense", errlen);
		return -1;
	}
	return found;
}

/* the newest of its tags by version, with no release: GitHub's zip of
   the source at it as its one file (decided 22 Nov 2026) */
static int newest_tag(const char *full, GHREL *rel, char *err, int errlen)
{
	char path[160], key[16], name[40];
	SBUF b;
	JSON js;
	int st;
	snprintf(path, sizeof(path), "/repos/%s/tags?per_page=100", full);
	sb_init(&b);
	st = ask(path, HTTP_GZIP, &b, MAXANSWER, err, errlen);
	if (st != 200) {
		sb_free(&b);
		return st == 404 ? 0 : -1;
	}
	memset(rel, 0, sizeof(*rel));
	json_init(&js, b.s, b.len);
	if (json_array(&js))
		while (json_next(&js)) {
			name[0] = 0;
			if (json_object(&js))
				while (json_key(&js, key, sizeof(key))) {
					if (!strcmp(key, "name"))
						json_string(&js, name, sizeof(name));
					else
						json_skip(&js);
				}
			if (name[0] && strlen(name) < sizeof(rel->tag) - 1 && gh_valid_ref(name) &&
			    (!rel->tag[0] || gh_vercmp(name, rel->tag) > 0))
				str_copy(rel->tag, name, sizeof(rel->tag));
		}
	sb_free(&b);
	if (js.err) {
		str_copy(err, "GitHub's answer didn't make sense", errlen);
		return -1;
	}
	if (!rel->tag[0])
		return 0;
	rel->source = 1;
	rel->nasset = 1;
	rel->asset[0].id = 0;
	rel->asset[0].size = -1;
	snprintf(rel->asset[0].name, sizeof(rel->asset[0].name), "%s.zip", rel->tag);
	return 1;
}

int gh_latest(const char *full, GHREL *rel, char *err, int errlen)
{
	char path[160];
	SBUF b;
	JSON js;
	int st, skip;
	memset(rel, 0, sizeof(*rel));
	if (!gh_valid_full(full)) {
		str_copy(err, "not a repository's name", errlen);
		return -1;
	}
	snprintf(path, sizeof(path), "/repos/%s/releases/latest", full);
	sb_init(&b);
	st = ask(path, HTTP_GZIP, &b, MAXANSWER, err, errlen);
	if (st == 404) {
		/* no release, or no repository: GitHub says the same; ask */
		sb_reset(&b);
		snprintf(path, sizeof(path), "/repos/%s", full);
		st = ask(path, HTTP_GZIP, &b, MAXANSWER, err, errlen);
		sb_free(&b);
		if (st < 0)
			return -1;
		if (st == 404) {
			str_copy(err, "GitHub has no such repository", errlen);
			return 0;
		}
		/* with no full release: its newest pre-release, else its newest
		   tag (decided 22 Nov 2026) */
		if ((st = newest_release(full, rel, err, errlen)) != 0 ||
		    (st = newest_tag(full, rel, err, errlen)) != 0)
			return st;
		str_copy(err, "it has no release yet", errlen);
		return 0;
	}
	if (st < 0) {
		sb_free(&b);
		return -1;
	}
	json_init(&js, b.s, b.len);
	rel_from(&js, rel, 1, &skip);
	sb_free(&b);
	if (js.err || !rel->tag[0]) {
		str_copy(err, "GitHub's answer didn't make sense", errlen);
		return -1;
	}
	return 1;
}

/* where a file of it comes from: a release's file by its id, or the
   source at a tag (its name TAG.zip), which GitHub sends from another host */
static void file_path(char *path, int size, const char *full, const GHASSET *a)
{
	size_t n = strlen(a->name);
	if (a->id)
		snprintf(path, size, "/repos/%s/releases/assets/%ld", full, a->id);
	else
		snprintf(path, size, "/repos/%s/zipball/%.*s", full, (int)(n > 4 ? n - 4 : 0), a->name);
}

/* the most a file of unknown size may be */
#define SOURCEMAX (64L * 1024 * 1024)

typedef struct {
	int h;
	long n;
} TOFILE;

static int to_file(void *u, const char *p, long n)
{
	TOFILE *t = u;
	if (pf_write(t->h, p, n) != n)
		return 1;
	t->n += n;
	return 0;
}

int gh_download_file(const char *full, const GHASSET *a, const char *file, char *err, int errlen)
{
	char path[160];
	SBUF b;
	TOFILE t;
	int st;
	if (!gh_valid_full(full)) {
		str_copy(err, "not a repository's name", errlen);
		return 0;
	}
	t.h = pf_open(file, PF_WRITE);
	t.n = 0;
	if (t.h < 0) {
		snprintf(err, errlen, "can't write %.60s: is the disk full or locked?", file);
		return 0;
	}
	sb_init(&b);
	file_path(path, sizeof(path), full, a);
	http_sink(to_file, &t);
	st = ask(path, HTTP_OCTET, &b, a->size >= 0 ? a->size : SOURCEMAX, err, errlen);
	http_sink(0, 0);
	pf_close(t.h);
	sb_free(&b);
	if (st == 404) {
		str_copy(err, "the file is gone from GitHub", errlen);
		return 0;
	}
	if (st < 0)
		return 0;
	if (a->size >= 0 && t.n != a->size) {
		str_copy(err, "the file came short", errlen);
		return 0;
	}
	return 1;
}

typedef struct {
	char *buf;
	long cap, len, n;	/* its size, what is in it, the whole so far */
	int h;			/* the file, once it is needed, or -1 */
	const char *file;
} TOBUF;

static int buf_flush(TOBUF *t)
{
	if (t->h < 0 && (t->h = pf_open(t->file, PF_WRITE)) < 0)
		return 1;
	if (t->len && pf_write(t->h, t->buf, t->len) != t->len)
		return 1;
	t->len = 0;
	return 0;
}

static int to_buf(void *u, const char *p, long n)
{
	TOBUF *t = u;
	while (n > 0) {
		long k = t->cap - t->len;
		if (!k) {
			if (buf_flush(t))
				return 1;
			k = t->cap;
		}
		if (k > n)
			k = n;
		memcpy(t->buf + t->len, p, (size_t)k);
		t->len += k;
		t->n += k;
		p += k;
		n -= k;
	}
	return 0;
}

int gh_download_mem(const char *full, const GHASSET *a, const char *file, long room, char **mem,
		    long *len, char *err, int errlen)
{
	char path[160];
	SBUF b;
	TOBUF t;
	int st, ok = 1;
	unsigned long t0;
	*mem = 0;
	if (!gh_valid_full(full)) {
		str_copy(err, "not a repository's name", errlen);
		return 0;
	}
	memset(&t, 0, sizeof(t));
	t.h = -1;
	t.file = file;
	/* the whole file when it fits, else as much as there is room for */
	t.cap = a->size > 0 && a->size <= room ? a->size : room;
	if (t.cap < 32768L)
		t.cap = 32768L;
	while (!(t.buf = pf_big_alloc(t.cap)) && t.cap > 32768L)
		t.cap /= 2;
	if (!t.buf) {
		str_copy(err, "not enough memory for the download", errlen);
		return 0;
	}
	sb_init(&b);
	file_path(path, sizeof(path), full, a);
	http_sink(to_buf, &t);
	t0 = pf_ms();
	st = ask(path, HTTP_OCTET, &b, a->size >= 0 ? a->size : SOURCEMAX, err, errlen);
	t0 = pf_ms() - t0;
	http_sink(0, 0);
	sb_free(&b);
	*len = t.n;
	{
		/* the download's own rate, apart from the unpacking after it,
		   for a report of a slow update (7 Dec 2026) */
		char m[120];
		snprintf(m, sizeof(m), "%s: %ld bytes in %lu ms, %lu KB/s", a->name, t.n, t0,
			 t0 ? (unsigned long)t.n * 125UL / 128UL / t0 : 0UL);
		conn_log("EUPD", " -- ", m, (long)strlen(m));
	}
	if (st == 404) {
		str_copy(err, "the file is gone from GitHub", errlen);
		ok = 0;
	} else if (st < 0) {
		ok = 0;
	} else if (a->size >= 0 && t.n != a->size) {
		str_copy(err, "the file came short", errlen);
		ok = 0;
	}
	if (ok && t.h < 0) {
		*mem = t.buf;			/* all of it, in memory */
		return 1;
	}
	if (ok && buf_flush(&t)) {		/* the rest, after the last write */
		snprintf(err, errlen, "can't write %.60s: is the disk full or locked?", file);
		ok = 0;
	}
	if (t.h >= 0)
		pf_close(t.h);
	pf_big_free(t.buf);
	return ok;
}

int gh_download(const char *full, const GHASSET *a, SBUF *out, long max, char *err, int errlen)
{
	char path[160];
	long before = out->len;
	int st;
	if (!gh_valid_full(full) || a->size > max) {
		str_copy(err, a->size > max ? "the file is too big for this Atari's memory" :
			 "not a repository's name", errlen);
		return 0;
	}
	/* the room it needs, at once: no doubling while it comes */
	if (a->size > 0 && !sb_reserve(out, a->size)) {
		str_copy(err, "not enough memory for the file", errlen);
		return 0;
	}
	file_path(path, sizeof(path), full, a);
	st = ask(path, HTTP_OCTET, out, max, err, errlen);
	if (st == 404) {
		str_copy(err, "the file is gone from GitHub", errlen);
		return 0;
	}
	if (st < 0)
		return 0;
	if (a->size >= 0 && out->len - before != a->size) {
		str_copy(err, "the file came short", errlen);
		return 0;
	}
	return 1;
}

/* ---------------- what is new: the releases' notes ---------------- */

/* the end of a link's or an image's text at s (just past its '['), when
   "](" and a ')' follow on the line: the ']', else 0 */
static char *link_end(char *s)
{
	char *e = s;
	while (*e && *e != '\n' && *e != ']')
		e++;
	if (*e != ']' || e[1] != '(')
		return 0;
	if (!strchr(e + 2, ')') || (strchr(e + 2, '\n') && strchr(e + 2, '\n') < strchr(e + 2, ')')))
		return 0;
	return e;
}

long gh_plain(char *s)
{
	char *r = s, *w = s;
	int blank = 1;		/* the last line written was blank (or none yet) */
	while (*r) {
		char *line = w, *e;
		int n = 0;
		/* the line's start: its indent, a heading's #s, a list's mark, a quote's > */
		while (*r == ' ' || *r == '\t') {
			if (n < 6)
				*w++ = ' ', n++;
			r++;
		}
		if (*r == '#') {
			e = r;
			while (*e == '#')
				e++;
			if (*e == ' ' || *e == '\t' || *e == '\n' || *e == '\r' || !*e) {
				r = e;
				while (*r == ' ' || *r == '\t')
					r++;
			}
		} else if (*r == '>') {
			r++;
			if (*r == ' ')
				r++;
		} else if ((*r == '*' || *r == '+' || *r == '-') && (r[1] == ' ' || r[1] == '\t')) {
			/* a rule (--- or * * *) is no list mark */
			*w++ = '-';
			*w++ = ' ';
			r += 2;
		}
		/* a rule line: ---, ***, ___ */
		e = r;
		while (*e == '-' || *e == '*' || *e == '_' || *e == ' ')
			e++;
		if ((*e == '\n' || *e == '\r' || !*e) && e - r >= 3 && (*r == '-' || *r == '*' || *r == '_')) {
			/* (gone whole, no blank line for it) */
			w = line;
			r = *e == '\r' ? e + 1 : e;
			if (*r == '\n')
				r++;
			continue;
		}
		/* the rest of the line, its marks taken out */
		while (*r && *r != '\n') {
			if (*r == '\r') {
				r++;
			} else if (r[0] == '<' && r[1] == '!' && r[2] == '-' && r[3] == '-') {
				char *c = strstr(r + 4, "-->");
				r = c ? c + 3 : r + strlen(r);
			} else if ((r[0] == '*' && r[1] == '*') || (r[0] == '_' && r[1] == '_') || (r[0] == '~' && r[1] == '~')) {
				r += 2;
			} else if (*r == '`') {
				r++;
			} else if ((*r == '[' || (r[0] == '!' && r[1] == '[')) && (e = link_end(r + (*r == '!') + 1)) != 0) {
				char *t = r + (*r == '!') + 1;
				memmove(w, t, e - t);	/* w <= t: in place */
				w += e - t;
				r = strchr(e, ')') + 1;
			} else {
				*w++ = *r++;
			}
		}
		if (*r == '\n')
			r++;
		/* trailing spaces off; a blank line kept only after a line of text */
		while (w > line && w[-1] == ' ')
			w--;
		if (w == line) {
			if (!blank)
				*w++ = '\n';
			blank = 1;
		} else {
			*w++ = '\n';
			blank = 0;
		}
	}
	/* no blank lines at the end */
	while (w > s && w[-1] == '\n' && (w - 1 == s || w[-2] == '\n'))
		w--;
	*w = 0;
	return w - s;
}

#define NOTEMAX 32000L		/* of one release's notes: GitHub allows 125,000 */

int gh_whats_new(const char *full, const char *have, int max, char **text, char *err, int errlen)
{
	char path[160], key[24], tag[40], name[64], date[24];
	char *body;
	SBUF b, out;
	JSON js;
	int st, n = 0, pre, any = 0;
	*text = 0;
	js.err = 0;
	if (!gh_valid_full(full)) {
		str_copy(err, "not a repository's name", errlen);
		return -1;
	}
	if (!(body = malloc(NOTEMAX))) {
		str_copy(err, "not enough memory", errlen);
		return -1;
	}
	snprintf(path, sizeof(path), "/repos/%s/releases?per_page=%d", full, max);
	sb_init(&b);
	sb_init(&out);
	st = ask(path, HTTP_GZIP, &b, MAXANSWER, err, errlen);
	if (st == 404) {
		str_copy(err, "GitHub has no such repository", errlen);
		st = -1;
	}
	if (st < 0) {
		sb_free(&b);
		free(body);
		return -1;
	}
	/* pre-releases left out as releases/latest leaves them; with no full
	   release, they are what EUpdate takes (gh_latest), so theirs */
	for (pre = 0; pre < 2 && !n && !js.err && (!pre || any); pre++) {
		json_init(&js, b.s, b.len);
		if (json_array(&js))
			while (n < max && json_next(&js)) {
				int skip = 0;
				tag[0] = name[0] = date[0] = body[0] = 0;
				if (!json_object(&js)) {
					json_skip(&js);
					continue;
				}
				while (json_key(&js, key, sizeof(key))) {
					if (!strcmp(key, "tag_name"))
						json_string(&js, tag, sizeof(tag));
					else if (!strcmp(key, "name"))
						json_string(&js, name, sizeof(name));
					else if (!strcmp(key, "published_at"))
						json_string(&js, date, sizeof(date));
					else if (!strcmp(key, "body"))
						json_string(&js, body, NOTEMAX);
					else if (!strcmp(key, "draft"))
						skip |= json_bool(&js);
					else if (!strcmp(key, "prerelease"))
						skip |= json_bool(&js) && !pre;
					else
						json_skip(&js);
				}
				if (tag[0])
					any = 1;
				if (skip || !tag[0])
					continue;
				/* down to the one had; when it is the latest, its own notes */
				if (have && have[0] && !strcmp(tag, have) && n)
					break;
				date[10] = 0;
				if (name[0] && strcmp(name, tag))
					sb_printf(&out, "%s\f%s - %s (%s)\n", n ? "\n" : "", tag, name, date);
				else
					sb_printf(&out, "%s\f%s (%s)\n", n ? "\n" : "", tag, date);
				gh_plain(body);
				sb_adds(&out, body[0] ? body : "(no notes)");
				sb_addc(&out, '\n');
				n++;
				if (have && have[0] && !strcmp(tag, have))
					break;
			}
	}
	sb_free(&b);
	free(body);
	if (js.err) {
		sb_free(&out);
		str_copy(err, "GitHub's answer didn't make sense", errlen);
		return -1;
	}
	if (!n) {
		sb_free(&out);
		str_copy(err, any ? "it has no release yet" : "it has no release notes: only tags, or nothing yet",
			 errlen);
		return 0;
	}
	if (!(*text = out.s)) {	/* (n > 0: it holds the lines, unless memory ran out) */
		str_copy(err, "not enough memory", errlen);
		return -1;
	}
	return n;
}

/* a tag EUpdate takes: letters, digits and . _ - + only (it goes into
   an address and a file's name as it is) */
int gh_valid_ref(const char *ref)
{
	if (!*ref || *ref == '.')
		return 0;
	for (; *ref; ref++)
		if (!isalnum((unsigned char)*ref) && !strchr("._-+", *ref))
			return 0;
	return 1;
}
