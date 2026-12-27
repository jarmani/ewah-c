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

/* Same measures as bench.c, with upstream. */

#include <stdint.h>
#include <stdio.h>
#include <time.h>

#include "ewah/ewah.h"

static double
now(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

int
main(void)
{
	ewah::EWAHBoolArray<uint64_t> a, b, r;
	uint64_t x = 1, p = 0, q = 0, s = 0;
	double t;
	int i;

	for (i = 0; i < 2000000; i++) {
		x ^= x << 13;
		x ^= x >> 7;
		x ^= x << 17;
		p += 1 + x % 200;
		q += 1 + (x >> 20) % 50;
		a.set(p);
		b.set(q);
	}
#define TIME(name, expr) do {						\
	t = now();							\
	for (i = 0; i < 20; i++)					\
		expr;							\
	printf("%-9s %.3f\n", name, now() - t);			\
} while (0)
	TIME("and", a.logicaland(b, r));
	TIME("or", a.logicalor(b, r));
	TIME("xor", a.logicalxor(b, r));
	TIME("andcount", s += a.logicalandcount(b));
	TIME("not", a.logicalnot(r));
	TIME("count", s += a.numberOfOnes());
	printf("check %llu\n", (unsigned long long)s);
	return 0;
}
