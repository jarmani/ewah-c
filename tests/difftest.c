/*
 * Copyright (c) 2026 Jonathan Armani <armani@openbsd.org>
 *
 * Permission to use, copy, modify, and distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */

/* Differential test, our side: same output as difftest-up.cpp. */

#include <err.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../ewah.h"
#include "gen.h"

typedef int (*opfn)(struct ewah *, const struct ewah *, const struct ewah *);
typedef uint64_t (*cntfn)(const struct ewah *, const struct ewah *);

static void	canon(const struct ewah *, const char *);

static void
mk(struct ewah *e)
{
	static uint64_t v[GEN_MAX];
	uint64_t pad = 0;
	size_t i, n;

	n = gen(v, &pad);
	ewah_init(e);
	for (i = 0; i < n; i++)
		if (ewah_set(e, v[i]) == -1)
			err(1, "set %llu", (unsigned long long)v[i]);
	if (pad != 0 && ewah_pad(e, pad) == -1)
		err(1, "pad");
}

static void
show(const char *what, const struct ewah *e, int size)
{
	struct ewah_iter it;
	uint64_t b, h = FNV0, n = 0;

	canon(e, what);
	ewah_iter_init(&it, e);
	while (ewah_iter_next(&it, &b)) {
		h = fnv(h, b);
		n++;
	}
	printf("%s %llu %llu %llu %016llx\n", what,
	    size ? (unsigned long long)e->nbits : 0,
	    (unsigned long long)ewah_count(e), (unsigned long long)n,
	    (unsigned long long)h);
}

static void
probe(const struct ewah *e)
{
	struct ewah_iter it;
	uint64_t b;
	int i;

	printf("get");
	for (i = 0; i < 16; i++)
		printf(" %d", ewah_get(e, rnd() % (e->nbits + 100)));
	ewah_iter_init(&it, e);
	for (i = 0; i < 8 && ewah_iter_next(&it, &b); i++)
		printf(" %d%d%d", b > 0 && ewah_get(e, b - 1), ewah_get(e, b),
		    ewah_get(e, b + 1));
	printf("\n");
}

/* Stored as the builder would store the same words, and sized right. */
static void
canon(const struct ewah *e, const char *what)
{
	struct ewah c = EWAH_INITIALIZER;
	unsigned char *p;
	size_t sz = ewah_size(e, 1);

	if (e->words != e->nbits / 64 + (e->nbits % 64 != 0))
		errx(1, "%s: %llu words for %llu bits", what,
		    (unsigned long long)e->words,
		    (unsigned long long)e->nbits);
	if ((p = malloc(sz)) == NULL)
		err(1, NULL);
	if (ewah_write(e, p, sz, 1) != sz || ewah_read(&c, p, sz, 1) != sz)
		err(1, "%s: write/read", what);
	if (c.len != e->len || c.words != e->words || c.nbits != e->nbits ||
	    (e->len > 0 && memcmp(c.buf, e->buf, e->len * 8) != 0))
		errx(1, "%s: not canonical", what);
	free(p);
	ewah_free(&c);
}

static void
append(struct ewah *r, const struct ewah *a, const struct ewah *b, int t)
{
	struct ewah_iter ia, ib, ir;
	uint64_t x, y, off = (a->nbits + 63) / 64 * 64;

	if (ewah_copy(r, a) == -1 || ewah_pad(r, off) == -1 ||
	    ewah_append(r, b) == -1)
		err(1, "append");
	ewah_iter_init(&ia, a);
	ewah_iter_init(&ib, b);
	ewah_iter_init(&ir, r);
	while (ewah_iter_next(&ia, &x))
		if (!ewah_iter_next(&ir, &y) || x != y)
			errx(1, "%d: append", t);
	while (ewah_iter_next(&ib, &x))
		if (!ewah_iter_next(&ir, &y) || x + off != y)
			errx(1, "%d: append", t);
	if (ewah_iter_next(&ir, &y) || r->nbits != off + b->nbits)
		errx(1, "%d: append", t);
}

int
main(int argc, char *argv[])
{
	static const char *names[] = { "and", "or", "xor", "andnot" };
	static const opfn ops[] = { ewah_and, ewah_or, ewah_xor, ewah_andnot };
	static const cntfn cnts[] = { ewah_andcount, ewah_orcount,
	    ewah_xorcount, ewah_andnotcount };
	struct ewah a, b, r, n, nn;
	const char *rfile = NULL, *wfile = NULL;
	FILE *wf = NULL;
	unsigned char *rbuf = NULL;
	size_t rlen = 0, roff = 0, got;
	int ch, i, t, iters = 1000;

	while ((ch = getopt(argc, argv, "n:r:w:")) != -1) {
		switch (ch) {
		case 'n':
			iters = atoi(optarg);
			break;
		case 'r':
			rfile = optarg;
			break;
		case 'w':
			wfile = optarg;
			break;
		default:
			fprintf(stderr, "usage: difftest [-n iters] "
			    "[-r file] [-w file]\n");
			return 1;
		}
	}
	if (rfile != NULL) {
		FILE *f;
		long sz;

		if ((f = fopen(rfile, "rb")) == NULL ||
		    fseek(f, 0, SEEK_END) == -1 || (sz = ftell(f)) < 0)
			err(1, "%s", rfile);
		rewind(f);
		rlen = sz;
		if ((rbuf = malloc(rlen + 1)) == NULL)
			err(1, NULL);
		if (fread(rbuf, 1, rlen, f) != rlen)
			err(1, "%s", rfile);
		fclose(f);
	}
	if (wfile != NULL && (wf = fopen(wfile, "wb")) == NULL)
		err(1, "%s", wfile);

	ewah_init(&r);
	ewah_init(&n);
	ewah_init(&nn);
	for (t = 0; t < iters; t++) {
		mk(&a);
		mk(&b);
		printf("== %d\n", t);
		show("a", &a, 1);
		show("b", &b, 1);
		for (i = 0; i < 4; i++) {
			if (ops[i](&r, &a, &b) == -1)
				err(1, "%s", names[i]);
			/* upstream sizes andnot after the operand read last */
			show(names[i], &r, i != 3);
			printf("%scount %llu\n", names[i],
			    (unsigned long long)cnts[i](&a, &b));
		}
		/* a | (a & ~b) == a, with the result as an operand */
		if (ewah_or(&r, &a, &r) == -1)
			err(1, "or");
		if (!ewah_equal(&r, &a) || r.nbits < a.nbits)
			errx(1, "%d: aliased or", t);
		canon(&r, "aliased or");
		ewah_clear(&nn);
		if (ewah_or(&nn, &a, &nn) == -1)
			err(1, "or");
		printf("eq %d %d %d int %d\n", ewah_equal(&a, &b),
		    ewah_equal(&a, &nn), ewah_equal(&nn, &a),
		    ewah_intersects(&a, &b));
		if (ewah_not(&n, &a) == -1 || ewah_not(&nn, &n) == -1)
			err(1, "not");
		/* upstream operator== can fail after padWithZeroes */
		printf("not %llu %llu %llu %llu %llu\n",
		    (unsigned long long)n.nbits,
		    (unsigned long long)ewah_count(&n),
		    (unsigned long long)ewah_andcount(&n, &a),
		    (unsigned long long)ewah_orcount(&n, &a),
		    (unsigned long long)ewah_xorcount(&nn, &a));
		if (!ewah_equal(&nn, &a) || nn.nbits != a.nbits)
			errx(1, "%d: not not", t);
		canon(&n, "not");
		canon(&nn, "not not");
		/* upstream padWithZeroes can add a word: checked here only */
		append(&r, &a, &b, t);
		canon(&r, "append");
		probe(&a);

		if (wf != NULL) {
			unsigned char *p;
			size_t sz = ewah_size(&a, 1);

			if ((p = malloc(sz)) == NULL)
				err(1, NULL);
			if (ewah_write(&a, p, sz, 1) != sz ||
			    fwrite(p, 1, sz, wf) != sz)
				err(1, "write");
			free(p);
		}
		if (rbuf != NULL) {
			got = ewah_read(&r, rbuf + roff, rlen - roff, 1);
			if (got == 0)
				err(1, "read %d", t);
			roff += got;
			if (!ewah_equal(&r, &a) || r.nbits != a.nbits)
				errx(1, "read %d: differs", t);
		}
		ewah_free(&a);
		ewah_free(&b);
	}
	if (rbuf != NULL && roff != rlen)
		errx(1, "read: %zu bytes left", rlen - roff);
	if (wf != NULL && fclose(wf) == EOF)
		err(1, "%s", wfile);
	ewah_free(&r);
	ewah_free(&n);
	ewah_free(&nn);
	free(rbuf);
	return 0;
}
