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

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../ewah.h"

static int fails;

#define CHECK(x) do {							\
	if (!(x)) {							\
		printf("%s:%d: %s\n", __FILE__, __LINE__, #x);		\
		fails++;						\
	}								\
} while (0)

static void
empty(void)
{
	struct ewah a = EWAH_INITIALIZER, b = EWAH_INITIALIZER;
	struct ewah_iter it;
	unsigned char buf[32];
	uint64_t x;

	CHECK(ewah_count(&a) == 0 && !ewah_get(&a, 0));
	CHECK(ewah_and(&b, &a, &a) == 0 && b.nbits == 0 && b.len == 0);
	CHECK(ewah_not(&b, &a) == 0 && ewah_count(&b) == 0);
	CHECK(ewah_equal(&a, &b) && !ewah_intersects(&a, &b));
	ewah_iter_init(&it, &a);
	CHECK(!ewah_iter_next(&it, &x) && !ewah_iter_word(&it, &x));
	/* written as one empty marker, like upstream */
	CHECK(ewah_size(&a, 1) == 24 && ewah_write(&a, buf, 24, 1) == 24);
	CHECK(ewah_write(&a, buf, 23, 1) == 0);
	CHECK(ewah_read(&b, buf, 24, 1) == 24 && b.len == 0);
	ewah_free(&b);
}

static void
errors(void)
{
	struct ewah a = EWAH_INITIALIZER, b = EWAH_INITIALIZER;

	CHECK(ewah_set(&a, 10) == 0);
	errno = 0;
	CHECK(ewah_set(&a, 10) == -1 && errno == EINVAL);
	CHECK(ewah_set(&a, 3) == -1 && errno == EINVAL);
	CHECK(ewah_set(&a, UINT64_MAX) == -1 && errno == EINVAL);
	CHECK(ewah_append(&a, &b) == -1 && errno == EINVAL);
	CHECK(ewah_addword(&a, 1, 0) == -1 && errno == EINVAL);
	CHECK(ewah_addword(&a, 1, 65) == -1 && errno == EINVAL);
	CHECK(ewah_count(&a) == 1 && a.nbits == 11);
	ewah_free(&a);
}

static void
setget(void)
{
	struct ewah a = EWAH_INITIALIZER, n = EWAH_INITIALIZER;
	uint64_t i, big = (1ULL << 40) + 5;

	/* a full word turns into a run */
	for (i = 64; i < 128; i++)
		CHECK(ewah_set(&a, i) == 0);
	CHECK(a.len == 2 && a.words == 2 && ewah_count(&a) == 64);
	/* longer than a marker can count: 2^34 words */
	CHECK(ewah_set(&a, big) == 0);
	CHECK(a.len == 8 && a.nbits == big + 1);
	CHECK(ewah_get(&a, 64) && ewah_get(&a, 127) && !ewah_get(&a, 128));
	CHECK(ewah_get(&a, big) && !ewah_get(&a, big - 1));
	CHECK(!ewah_get(&a, big + 1) && !ewah_get(&a, UINT64_MAX));
	CHECK(ewah_not(&n, &a) == 0 && n.nbits == big + 1);
	CHECK(ewah_count(&n) == big + 1 - 65);
	CHECK(ewah_not(&n, &n) == 0 && ewah_equal(&n, &a));
	/* addword starts a new word */
	CHECK(ewah_addword(&a, 0x5, 3) == 0);
	CHECK(a.nbits == (big / 64 + 1) * 64 + 3 && ewah_count(&a) == 67);
	/* bits past the size are dropped */
	ewah_clear(&a);
	CHECK(ewah_addword(&a, ~0ULL, 3) == 0);
	CHECK(a.nbits == 3 && ewah_count(&a) == 3);
	ewah_free(&a);
	ewah_free(&n);
}

static void
ops(void)
{
	struct ewah a = EWAH_INITIALIZER, b = EWAH_INITIALIZER;
	struct ewah r = EWAH_INITIALIZER;
	uint64_t i;

	for (i = 0; i < 1000; i += 3)
		ewah_set(&a, i);
	for (i = 0; i < 5000; i += 5)
		ewah_set(&b, i);
	CHECK(ewah_andcount(&a, &b) == 67 && ewah_orcount(&a, &b) == 1267);
	CHECK(ewah_xorcount(&a, &b) == 1200);
	CHECK(ewah_andnotcount(&a, &b) == 267);
	CHECK(ewah_andnotcount(&b, &a) == 933);
	/* the result may be an operand */
	CHECK(ewah_xor(&a, &a, &b) == 0 && ewah_count(&a) == 1200);
	CHECK(a.nbits == 4996);
	CHECK(ewah_xor(&a, &a, &b) == 0 && ewah_count(&a) == 334);
	CHECK(ewah_and(&r, &a, &b) == 0 && ewah_count(&r) == 67);
	/* append needs whole words */
	CHECK(ewah_pad(&r, 5056) == 0 && ewah_append(&r, &b) == 0);
	CHECK(ewah_count(&r) == 1067 && r.nbits == 5056 + b.nbits);
	CHECK(ewah_get(&r, 5056) && ewah_get(&r, 5061) && !ewah_get(&r, 5057));
	ewah_free(&a);
	ewah_free(&b);
	ewah_free(&r);
}

static void
serial(void)
{
	struct ewah a = EWAH_INITIALIZER, b = EWAH_INITIALIZER;
	unsigned char buf[256];
	uint64_t w[6];
	size_t sz;

	ewah_set(&a, 1);
	ewah_set(&a, 1000);
	sz = ewah_size(&a, 1);
	CHECK(ewah_write(&a, buf, sizeof(buf), 1) == sz);
	/* unaligned input */
	memmove(buf + 1, buf, sz);
	CHECK(ewah_read(&b, buf + 1, sz, 1) == sz);
	CHECK(ewah_equal(&a, &b) && b.nbits == 1001);
	CHECK(ewah_read(&b, buf + 1, sz - 1, 1) == 0 && errno == EINVAL);
	CHECK(ewah_equal(&a, &b));

	/* literal count past the end */
	w[0] = 64;
	w[1] = 1;
	w[2] = 1ULL << 34;
	CHECK(ewah_read(&b, w, 24, 1) == 0 && errno == EINVAL);
	/* size in bits smaller than the words */
	w[0] = 64;
	w[1] = 1;
	w[2] = 2ULL << 1 | 1;	/* two words of ones */
	CHECK(ewah_read(&b, w, 24, 1) == 0 && errno == EINVAL);
	/* bits set past the size, in a literal and in a run */
	w[0] = 3;
	w[1] = 2;
	w[2] = 1ULL << 33;
	w[3] = 0xff;
	CHECK(ewah_read(&b, w, 32, 1) == 0 && errno == EINVAL);
	w[3] = 0x7;
	CHECK(ewah_read(&b, w, 32, 1) == 32 && ewah_count(&b) == 3);
	w[1] = 1;
	w[2] = 1ULL << 1 | 1;
	CHECK(ewah_read(&b, w, 24, 1) == 0 && errno == EINVAL);
	/* larger: padded; non canonical: rewritten */
	w[0] = 1000;
	w[1] = 2;
	w[2] = 1ULL << 33;	/* one literal, which is zero */
	w[3] = 0;
	CHECK(ewah_read(&b, w, 32, 1) == 32);
	CHECK(b.nbits == 1000 && b.words == 16 && b.len == 1);
	/* as many missing words as a marker can count, then one more */
	w[0] = 0xffffffffULL * 64;
	w[1] = 1;
	w[2] = 0;
	CHECK(ewah_read(&b, w, 24, 1) == 24 && b.nbits == w[0] && b.len == 1);
	w[0]++;
	CHECK(ewah_read(&b, w, 24, 1) == 0 && errno == EINVAL);
	w[0] = UINT64_MAX;
	CHECK(ewah_read(&b, w, 24, 1) == 0 && errno == EINVAL);
	/* without the size */
	w[0] = 1;
	w[1] = 3ULL << 1 | 1;
	CHECK(ewah_read(&b, w, 16, 0) == 16);
	CHECK(b.nbits == 192 && ewah_count(&b) == 192);
	ewah_free(&a);
	ewah_free(&b);
}

int
main(void)
{
	empty();
	errors();
	setget();
	ops();
	serial();
	if (fails)
		printf("%d failed\n", fails);
	return fails != 0;
}
