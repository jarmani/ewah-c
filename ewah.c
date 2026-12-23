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
#include <stdlib.h>
#include <string.h>

#include "ewah.h"

#define RUNMAX		0xffffffffULL
#define LITMAX		0x7fffffffULL
#define RUN(m)		(((m) >> 1) & RUNMAX)
#define LIT(m)		((m) >> 33)
#define RUN1		(1ULL << 1)
#define LIT1		(1ULL << 33)

static int
grow(struct ewah *e, size_t n)
{
	uint64_t *p;
	size_t cap;

	if (e->cap - e->len >= n)
		return 0;
	if (n > SIZE_MAX / 16 - e->len) {
		errno = ENOMEM;
		return -1;
	}
	cap = e->len + n;
	if (cap < e->cap * 2)
		cap = e->cap * 2;
	if (cap < 4)
		cap = 4;
	if ((p = reallocarray(e->buf, cap, sizeof(*p))) == NULL)
		return -1;
	e->buf = p;
	e->cap = cap;
	return 0;
}

/* Append n clean words of the given bit. */
static int
addrun(struct ewah *e, int bit, uint64_t n)
{
	uint64_t *m, k;

	while (n > 0) {
		m = e->len > 0 ? &e->buf[e->rlw] : NULL;
		if (m != NULL && RUN(*m) == 0 && LIT(*m) == 0)
			*m = bit;
		if (m == NULL || LIT(*m) != 0 || (*m & 1) != (uint64_t)bit ||
		    RUN(*m) == RUNMAX) {
			if (grow(e, 1) == -1)
				return -1;
			e->rlw = e->len;
			m = &e->buf[e->len++];
			*m = bit;
		}
		k = RUNMAX - RUN(*m);
		if (k > n)
			k = n;
		*m += k * RUN1;
		e->words += k;
		n -= k;
	}
	return 0;
}

/* Append one word as a clean word if it is one. */
static int
addlit(struct ewah *e, uint64_t w)
{
	if (w == 0 || w == ~0ULL)
		return addrun(e, w != 0, 1);
	if (grow(e, 2) == -1)
		return -1;
	if (e->len == 0 || LIT(e->buf[e->rlw]) == LITMAX) {
		e->rlw = e->len;
		e->buf[e->len++] = 0;
	}
	e->buf[e->rlw] += LIT1;
	e->buf[e->len++] = w;
	e->words++;
	return 0;
}

/* Remove the last word and return it. */
static uint64_t
poplast(struct ewah *e)
{
	uint64_t *m = &e->buf[e->rlw], w;

	if (LIT(*m) > 0) {
		w = e->buf[--e->len];
		*m -= LIT1;
	} else {
		w = (*m & 1) ? ~0ULL : 0;
		*m -= RUN1;
	}
	e->words--;
	return w;
}

void
ewah_init(struct ewah *e)
{
	memset(e, 0, sizeof(*e));
}

void
ewah_free(struct ewah *e)
{
	free(e->buf);
	ewah_init(e);
}

void
ewah_clear(struct ewah *e)
{
	e->len = e->rlw = 0;
	e->words = e->nbits = 0;
}

int
ewah_copy(struct ewah *dst, const struct ewah *src)
{
	uint64_t *p = NULL;

	if (dst == src)
		return 0;
	if (src->len > 0) {
		if ((p = reallocarray(NULL, src->len, sizeof(*p))) == NULL)
			return -1;
		memcpy(p, src->buf, src->len * sizeof(*p));
	}
	free(dst->buf);
	*dst = *src;
	dst->buf = p;
	dst->cap = src->len;
	return 0;
}

int
ewah_set(struct ewah *e, uint64_t i)
{
	uint64_t n = i / 64, w = 0;

	if (i < e->nbits || i == UINT64_MAX) {
		errno = EINVAL;
		return -1;
	}
	if (n >= e->words) {
		if (grow(e, 3 + (n - e->words) / RUNMAX) == -1)
			return -1;
		addrun(e, 0, n - e->words);
	} else {
		if (grow(e, 2) == -1)
			return -1;
		w = poplast(e);
	}
	addlit(e, w | 1ULL << (i % 64));
	e->nbits = i + 1;
	return 0;
}
