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
#define NWORDS(b)	((b) / 64 + ((b) % 64 != 0))

enum { AND, OR, XOR, ANDNOT };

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

/* Remove the last word and return it and an emptied marker goes too. */
static uint64_t
poplast(struct ewah *e)
{
	uint64_t *m = &e->buf[e->rlw], w;
	size_t i;

	if (LIT(*m) > 0) {
		w = e->buf[--e->len];
		*m -= LIT1;
	} else {
		w = (*m & 1) ? ~0ULL : 0;
		*m -= RUN1;
	}
	e->words--;
	if (RUN(*m) == 0 && LIT(*m) == 0) {
		e->len--;
		for (i = e->rlw = 0; i < e->len; i += 1 + LIT(e->buf[i]))
			e->rlw = i;
	}
	return w;
}

static int
fill(struct ewah_iter *it)
{
	uint64_t m;

	while (it->run == 0 && it->lit == 0) {
		if (it->p == it->end)
			return 0;
		m = *it->p++;
		it->bit = m & 1;
		it->run = RUN(m);
		it->lit = LIT(m);
	}
	return 1;
}

static uint64_t
word(struct ewah_iter *it)
{
	it->pos++;
	if (it->run > 0) {
		it->run--;
		return it->bit ? ~0ULL : 0;
	}
	it->lit--;
	return *it->p++;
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

int
ewah_get(const struct ewah *e, uint64_t i)
{
	struct ewah_iter it;
	uint64_t n = i / 64;

	if (i >= e->nbits)
		return 0;
	ewah_iter_init(&it, e);
	while (fill(&it)) {
		if (n < it.run)
			return it.bit;
		n -= it.run;
		it.run = 0;
		if (n < it.lit)
			return (it.p[n] >> (i % 64)) & 1;
		n -= it.lit;
		it.p += it.lit;
		it.lit = 0;
	}
	return 0;
}

int
ewah_addword(struct ewah *e, uint64_t w, unsigned int nbits)
{
	if (nbits == 0 || nbits > 64 || e->words >= UINT64_MAX / 64) {
		errno = EINVAL;
		return -1;
	}
	if (nbits < 64)
		w &= (1ULL << nbits) - 1;
	if (grow(e, 2) == -1)
		return -1;
	addlit(e, w);
	e->nbits = (e->words - 1) * 64 + nbits;
	return 0;
}

int
ewah_pad(struct ewah *e, uint64_t nbits)
{
	uint64_t n = NWORDS(nbits);

	if (nbits <= e->nbits)
		return 0;
	if (n > e->words) {
		if (grow(e, 1 + (n - e->words) / RUNMAX) == -1)
			return -1;
		addrun(e, 0, n - e->words);
	}
	e->nbits = nbits;
	return 0;
}

int
ewah_append(struct ewah *e, const struct ewah *x)
{
	size_t i = 0;
	uint64_t m, k;

	if (e->nbits % 64 != 0 || x->nbits > UINT64_MAX - e->nbits ||
	    e == x) {
		errno = EINVAL;
		return -1;
	}
	if (grow(e, 3 * x->len + 2) == -1)
		return -1;
	while (i < x->len) {
		m = x->buf[i++];
		addrun(e, m & 1, RUN(m));
		for (k = LIT(m); k > 0; k--)
			addlit(e, x->buf[i++]);
	}
	e->nbits += x->nbits;
	return 0;
}

uint64_t
ewah_count(const struct ewah *e)
{
	size_t i = 0;
	uint64_t m, k, n = 0;

	while (i < e->len) {
		m = e->buf[i++];
		if (m & 1)
			n += RUN(m) * 64;
		for (k = LIT(m); k > 0; k--)
			n += __builtin_popcountll(e->buf[i++]);
	}
	return n;
}

static uint64_t
op(int o, uint64_t a, uint64_t b)
{
	switch (o) {
	case AND:
		return a & b;
	case OR:
		return a | b;
	case XOR:
		return a ^ b;
	default:
		return a & ~b;
	}
}

/*
 * Walk both bitmaps together, the shorter one padded with zeroes:
 * build the result into dst, or count its bits into cnt, only until
 * there are some if any is set.
 */
static int
merge(struct ewah *dst, uint64_t *cnt, const struct ewah *a,
    const struct ewah *b, int o, int any)
{
	struct ewah t;
	struct ewah_iter ia, ib;
	uint64_t n, w;
	int ra, rb;

	ewah_init(&t);
	ewah_iter_init(&ia, a);
	ewah_iter_init(&ib, b);
	if (dst != NULL && grow(&t, a->len + b->len) == -1)
		return -1;
	for (;;) {
		ra = fill(&ia);
		rb = fill(&ib);
		if ((!ra && !rb) || (any && *cnt != 0))
			break;
		if ((!ra || ia.run > 0) && (!rb || ib.run > 0)) {
			if (!ra)
				n = ib.run;
			else if (!rb || ia.run < ib.run)
				n = ia.run;
			else
				n = ib.run;
			w = op(o, ra && ia.bit ? ~0ULL : 0,
			    rb && ib.bit ? ~0ULL : 0);
			if (ra)
				ia.run -= n;
			if (rb)
				ib.run -= n;
			if (cnt != NULL)
				*cnt += w ? n * 64 : 0;
			else if (addrun(&t, w != 0, n) == -1)
				goto fail;
		} else {
			w = op(o, ra ? word(&ia) : 0, rb ? word(&ib) : 0);
			if (cnt != NULL)
				*cnt += __builtin_popcountll(w);
			else if (addlit(&t, w) == -1)
				goto fail;
		}
	}
	if (dst != NULL) {
		t.nbits = a->nbits > b->nbits ? a->nbits : b->nbits;
		free(dst->buf);
		*dst = t;
	}
	return 0;
fail:
	free(t.buf);
	return -1;
}

int
ewah_and(struct ewah *dst, const struct ewah *a, const struct ewah *b)
{
	return merge(dst, NULL, a, b, AND, 0);
}

int
ewah_or(struct ewah *dst, const struct ewah *a, const struct ewah *b)
{
	return merge(dst, NULL, a, b, OR, 0);
}

int
ewah_xor(struct ewah *dst, const struct ewah *a, const struct ewah *b)
{
	return merge(dst, NULL, a, b, XOR, 0);
}

int
ewah_andnot(struct ewah *dst, const struct ewah *a, const struct ewah *b)
{
	return merge(dst, NULL, a, b, ANDNOT, 0);
}

static uint64_t
count(const struct ewah *a, const struct ewah *b, int o, int any)
{
	uint64_t n = 0;

	merge(NULL, &n, a, b, o, any);
	return n;
}

uint64_t
ewah_andcount(const struct ewah *a, const struct ewah *b)
{
	return count(a, b, AND, 0);
}

uint64_t
ewah_orcount(const struct ewah *a, const struct ewah *b)
{
	return count(a, b, OR, 0);
}

uint64_t
ewah_xorcount(const struct ewah *a, const struct ewah *b)
{
	return count(a, b, XOR, 0);
}

uint64_t
ewah_andnotcount(const struct ewah *a, const struct ewah *b)
{
	return count(a, b, ANDNOT, 0);
}

int
ewah_equal(const struct ewah *a, const struct ewah *b)
{
	return count(a, b, XOR, 1) == 0;
}

int
ewah_intersects(const struct ewah *a, const struct ewah *b)
{
	return count(a, b, AND, 1) != 0;
}

int
ewah_not(struct ewah *dst, const struct ewah *src)
{
	struct ewah t;
	size_t i = 0;
	uint64_t m, k, w;

	/* no literal is clean, nor will its complement be */
	ewah_init(&t);
	if (ewah_copy(&t, src) == -1 || grow(&t, 2) == -1) {
		free(t.buf);
		return -1;
	}
	while (i < t.len) {
		m = t.buf[i];
		t.buf[i++] = RUN(m) > 0 ? m ^ 1 : m;
		for (k = LIT(m); k > 0; k--, i++)
			t.buf[i] = ~t.buf[i];
	}
	if (t.nbits % 64 != 0) {
		w = poplast(&t);
		addlit(&t, w & ((1ULL << (t.nbits % 64)) - 1));
	}
	free(dst->buf);
	*dst = t;
	return 0;
}

void
ewah_iter_init(struct ewah_iter *it, const struct ewah *e)
{
	memset(it, 0, sizeof(*it));
	it->p = e->buf;
	it->end = e->buf + e->len;
}

int
ewah_iter_next(struct ewah_iter *it, uint64_t *bit)
{
	while (it->w == 0) {
		if (!fill(it))
			return 0;
		if (it->run > 0 && !it->bit) {
			it->pos += it->run;
			it->run = 0;
			continue;
		}
		it->w = word(it);
	}
	*bit = (it->pos - 1) * 64 + __builtin_ctzll(it->w);
	it->w &= it->w - 1;
	return 1;
}

int
ewah_iter_word(struct ewah_iter *it, uint64_t *w)
{
	if (!fill(it))
		return 0;
	*w = word(it);
	return 1;
}

/*
 * Serialized form: [size in bits] number of words, words, all 64-bit
 * in host order. An empty bitmap is written as a single empty marker.
 */
size_t
ewah_size(const struct ewah *e, int withbits)
{
	return (withbits ? 16 : 8) + 8 * (e->len > 0 ? e->len : 1);
}

size_t
ewah_write(const struct ewah *e, void *buf, size_t cap, int withbits)
{
	unsigned char *p = buf;
	uint64_t n = e->len > 0 ? e->len : 1, zero = 0;
	size_t size = ewah_size(e, withbits);

	if (cap < size)
		return 0;
	if (withbits) {
		memcpy(p, &e->nbits, 8);
		p += 8;
	}
	memcpy(p, &n, 8);
	p += 8;
	memcpy(p, e->len > 0 ? e->buf : &zero, 8 * n);
	return size;
}

static uint64_t
get64(const unsigned char *p, uint64_t i)
{
	uint64_t w;

	memcpy(&w, p + 8 * i, 8);
	return w;
}

size_t
ewah_read(struct ewah *e, const void *buf, size_t cap, int withbits)
{
	const unsigned char *p = buf;
	struct ewah t;
	uint64_t nbits = 0, n, m, k, i, words = 0;
	size_t hdr = withbits ? 16 : 8;

	ewah_init(&t);
	if (cap < hdr)
		goto inval;
	if (withbits)
		nbits = get64(p, 0);
	n = get64(p, withbits ? 1 : 0);
	p += hdr;
	if (n > (cap - hdr) / 8)
		goto inval;
	for (i = 0; i < n; ) {
		m = get64(p, i++);
		if (LIT(m) > n - i ||
		    RUN(m) + LIT(m) > UINT64_MAX / 64 - words)
			goto inval;
		words += RUN(m) + LIT(m);
		if (addrun(&t, m & 1, RUN(m)) == -1)
			goto fail;
		for (k = LIT(m); k > 0; k--)
			if (addlit(&t, get64(p, i++)) == -1)
				goto fail;
	}
	if (!withbits)
		nbits = t.words * 64;
	/* missing words are padded, within reason */
	if (NWORDS(nbits) < t.words || NWORDS(nbits) - t.words > RUNMAX)
		goto inval;
	/* no bit past the size */
	if (nbits % 64 != 0 && NWORDS(nbits) == t.words) {
		m = t.buf[t.rlw];
		k = LIT(m) > 0 ? t.buf[t.len - 1] : (m & 1) ? ~0ULL : 0;
		if (k >> (nbits % 64) != 0)
			goto inval;
	}
	if (ewah_pad(&t, nbits) == -1)
		goto fail;
	free(e->buf);
	*e = t;
	return hdr + 8 * n;
inval:
	errno = EINVAL;
fail:
	free(t.buf);
	return 0;
}
