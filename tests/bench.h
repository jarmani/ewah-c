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

/* The bitmaps and the timer of bench.c and bench-up.cpp. */

#include <stdint.h>
#include <stdio.h>
#include <time.h>

#define NBITS	2000000

/* bits set one by one (run 1) or in runs, after gaps of up to gap bits */
static const struct set {
	const char	*name;
	uint64_t	 gapa, gapb, run;
	int		 rounds;
} sets[] = {
	{ "dense", 20, 10, 1, 20 },	/* literals only */
	{ "mixed", 200, 50, 1, 2 },
	{ "sparse", 20000, 5000, 1, 1 },
	{ "runs", 20000, 5000, 2000, 100 }
};
#define NSETS	(sizeof(sets) / sizeof(sets[0]))

struct gen {
	uint64_t	x, pos, left;
};

static uint64_t
rnd(struct gen *g)
{
	g->x ^= g->x << 13;
	g->x ^= g->x >> 7;
	g->x ^= g->x << 17;
	return g->x >> 8;
}

static uint64_t
next(struct gen *g, uint64_t gap, uint64_t run)
{
	if (g->left == 0) {
		g->pos += rnd(g) % gap;
		g->left = 1 + rnd(g) % run;
	}
	g->left--;
	return ++g->pos;
}

static double
now(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

/* Best of 5, in ms per call. */
#define TIME(what, expr) do {						\
	double t, best = 1e9;						\
	int i, j;							\
									\
	for (j = 0; j < 5; j++) {					\
		t = now();						\
		for (i = 0; i < s->rounds; i++)				\
			expr;						\
		t = (now() - t) / s->rounds;				\
		if (t < best)						\
			best = t;					\
	}								\
	printf("%s %s %.4f\n", s->name, what, best);			\
} while (0)
