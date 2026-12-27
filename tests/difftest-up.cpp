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

/* Differential test, upstream side: same output as difftest.c. */

#include <err.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <fstream>

#include "ewah/ewah.h"
#include "gen.h"

typedef ewah::EWAHBoolArray<uint64_t> bitmap;

static void
mk(bitmap &e)
{
	static uint64_t v[GEN_MAX];
	uint64_t pad = 0;
	size_t i, n;

	n = gen(v, &pad);
	e.reset();
	for (i = 0; i < n; i++)
		if (!e.set(v[i]))
			errx(1, "set %llu", (unsigned long long)v[i]);
	if (pad != 0)
		e.padWithZeroes(pad);
}

static void
show(const char *what, const bitmap &e, bool size = true)
{
	uint64_t h = FNV0, n = 0;

	for (bitmap::const_iterator i = e.begin(); i != e.end(); ++i) {
		h = fnv(h, *i);
		n++;
	}
	printf("%s %llu %llu %llu %016llx\n", what,
	    size ? (unsigned long long)e.sizeInBits() : 0,
	    (unsigned long long)e.numberOfOnes(), (unsigned long long)n,
	    (unsigned long long)h);
}

static void
probe(const bitmap &e)
{
	int i;

	printf("get");
	for (i = 0; i < 16; i++)
		printf(" %d", e.get(rnd() % (e.sizeInBits() + 100)));
	i = 0;
	for (bitmap::const_iterator it = e.begin(); i < 8 && it != e.end();
	    ++it, i++) {
		uint64_t b = *it;
		printf(" %d%d%d", b > 0 && e.get(b - 1), e.get(b),
		    e.get(b + 1));
	}
	printf("\n");
}

int
main(int argc, char *argv[])
{
	bitmap a, b, r, n, nn;
	const char *rfile = NULL, *wfile = NULL;
	std::ifstream rf;
	std::ofstream wf;
	int ch, t, iters = 1000;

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
			fprintf(stderr, "usage: difftest-up [-n iters] "
			    "[-r file] [-w file]\n");
			return 1;
		}
	}
	if (rfile != NULL) {
		rf.open(rfile, std::ios::binary);
		if (!rf)
			err(1, "%s", rfile);
	}
	if (wfile != NULL) {
		wf.open(wfile, std::ios::binary);
		if (!wf)
			err(1, "%s", wfile);
	}

	for (t = 0; t < iters; t++) {
		mk(a);
		mk(b);
		printf("== %d\n", t);
		show("a", a);
		show("b", b);
		a.logicaland(b, r);
		show("and", r);
		printf("andcount %llu\n", (unsigned long long)a.logicalandcount(b));
		a.logicalor(b, r);
		show("or", r);
		printf("orcount %llu\n", (unsigned long long)a.logicalorcount(b));
		a.logicalxor(b, r);
		show("xor", r);
		printf("xorcount %llu\n", (unsigned long long)a.logicalxorcount(b));
		a.logicalandnot(b, r);
		show("andnot", r, false);
		printf("andnotcount %llu\n",
		    (unsigned long long)a.logicalandnotcount(b));
		nn.reset();
		nn = a.logicalor(nn);
		printf("eq %d %d %d int %d\n", a == b, a == nn, nn == a,
		    a.intersects(b));
		a.logicalnot(n);
		n.logicalnot(nn);
		printf("not %llu %llu %llu %llu %llu\n",
		    (unsigned long long)n.sizeInBits(),
		    (unsigned long long)n.numberOfOnes(),
		    (unsigned long long)n.logicalandcount(a),
		    (unsigned long long)n.logicalorcount(a),
		    (unsigned long long)nn.logicalxorcount(a));
		probe(a);

		if (wfile != NULL)
			a.write(wf);
		if (rfile != NULL) {
			r.read(rf);
			if (!rf || r != a || r.sizeInBits() != a.sizeInBits())
				errx(1, "read %d: differs", t);
		}
	}
	if (rfile != NULL && rf.peek() != EOF)
		errx(1, "read: bytes left");
	return 0;
}
