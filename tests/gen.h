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

/* Random bitmaps shared by both sides of the differential test. */

#define GEN_MAX		4096

static uint64_t gen_state = 88172645463325252ULL;

static uint64_t
rnd(void)
{
	gen_state ^= gen_state << 13;
	gen_state ^= gen_state >> 7;
	gen_state ^= gen_state << 17;
	return gen_state;
}

/* Increasing bit positions, and a size to pad to (0: none). */
static size_t
gen(uint64_t *v, uint64_t *pad)
{
	uint64_t pos = rnd() % 200, k;
	size_t n = 0;

	for (;;) {
		switch (rnd() % 7) {
		case 0:		/* runs of ones */
			for (k = rnd() % 400; k > 0 && n < GEN_MAX; k--)
				v[n++] = pos++;
			break;
		case 1:		/* scattered bits */
			for (k = rnd() % 60; k > 0 && n < GEN_MAX; k--) {
				pos += rnd() % 9;
				v[n++] = pos++;
			}
			break;
		case 2:
			pos += rnd() % 1000;
			break;
		case 3:
			pos += rnd() % (1ULL << 20);
			break;
		case 4:		/* longer than one marker can count */
			if (rnd() % 30 == 0)
				pos += (1ULL << 39) + rnd() % 1000;
			break;
		case 5:
			if (n > 0 && rnd() % 3 == 0)
				pos = v[n - 1] + 64 - v[n - 1] % 64;
			break;
		default:
			if (rnd() % 3 == 0 || n == GEN_MAX) {
				*pad = rnd() % 3 == 0 ? pos + rnd() % 300 : 0;
				return n;
			}
		}
	}
}

static uint64_t
fnv(uint64_t h, uint64_t x)
{
	int i;

	for (i = 0; i < 8; i++) {
		h ^= (x >> (8 * i)) & 0xff;
		h *= 0x100000001b3ULL;
	}
	return h;
}

#define FNV0	0xcbf29ce484222325ULL
