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

#include "ewah/ewah.h"
#include "bench.h"

int
main(void)
{
	const struct set *s;
	uint64_t n;
	int k;

	for (s = sets; s < sets + NSETS; s++) {
		ewah::EWAHBoolArray<uint64_t> a, b, c, r;
		struct gen ga = { 1, 0, 0 }, gb = { 2, 0, 0 };

		for (k = 0; k < NBITS; k++) {
			a.set(next(&ga, s->gapa, s->run));
			b.set(next(&gb, s->gapb, s->run));
		}
		c = a;
		n = 0;
		TIME("and", a.logicaland(b, r));
		TIME("or", a.logicalor(b, r));
		TIME("xor", a.logicalxor(b, r));
		TIME("andnot", a.logicalandnot(b, r));
		TIME("not", a.logicalnot(r));
		TIME("andcount", n += a.logicalandcount(b));
		TIME("orcount", n += a.logicalorcount(b));
		TIME("count", n += a.numberOfOnes());
		TIME("equal", n += a == c);
		TIME("intersects", n += a.intersects(b));
		printf("%s check %llu\n", s->name, (unsigned long long)n);
	}
	return 0;
}
