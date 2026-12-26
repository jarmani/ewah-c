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

/*
 * Allocation failures: ewah.c is built with reallocarray renamed to
 * fail_reallocarray, which fails once the budget of calls is spent.
 */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../ewah.h"

void	*fail_reallocarray(void *, size_t, size_t);

static long budget = -1;
static int fails;

#define CHECK(x) do {							\
	if (!(x)) {							\
		printf("%s, budget %d: %s\n", name, n, #x);		\
		fails++;						\
	}								\
} while (0)

void *
fail_reallocarray(void *p, size_t nmemb, size_t size)
{
	if (budget == 0) {
		errno = ENOMEM;
		return NULL;
	}
	if (budget > 0)
		budget--;
	return reallocarray(p, nmemb, size);
}

typedef int (*testfn)(struct ewah *, struct ewah *, struct ewah *);

static int t_set(struct ewah *d, struct ewah *a, struct ewah *b)
{ (void)a; (void)b; return ewah_set(d, d->nbits + (1ULL << 40)); }
static int t_pad(struct ewah *d, struct ewah *a, struct ewah *b)
{ (void)a; (void)b; return ewah_pad(d, d->nbits + (1ULL << 45)); }
static int t_addword(struct ewah *d, struct ewah *a, struct ewah *b)
{ (void)a; (void)b; return ewah_addword(d, 0x1234, 64); }
static int t_append(struct ewah *d, struct ewah *a, struct ewah *b)
{ (void)a; return ewah_append(d, b); }
static int t_and(struct ewah *d, struct ewah *a, struct ewah *b)
{ return ewah_and(d, a, b); }
static int t_or(struct ewah *d, struct ewah *a, struct ewah *b)
{ return ewah_or(d, a, b); }
static int t_xor(struct ewah *d, struct ewah *a, struct ewah *b)
{ return ewah_xor(d, a, b); }
static int t_andnot(struct ewah *d, struct ewah *a, struct ewah *b)
{ return ewah_andnot(d, a, b); }
static int t_not(struct ewah *d, struct ewah *a, struct ewah *b)
{ (void)b; return ewah_not(d, a); }
static int t_copy(struct ewah *d, struct ewah *a, struct ewah *b)
{ (void)b; return ewah_copy(d, a); }

static int
t_read(struct ewah *d, struct ewah *a, struct ewah *b)
{
	static unsigned char buf[1 << 20];
	size_t sz = ewah_size(a, 1);

	(void)b;
	if (sz > sizeof(buf) || ewah_write(a, buf, sz, 1) != sz)
		abort();
	return ewah_read(d, buf, sz, 1) == sz ? 0 : -1;
}

static void
tight(struct ewah *e)
{
	struct ewah t = EWAH_INITIALIZER;

	if (ewah_copy(&t, e) == -1)
		abort();
	ewah_free(e);
	*e = t;
}

static void
setup(struct ewah *a, struct ewah *b, struct ewah *d)
{
	uint64_t i;

	ewah_init(a);
	ewah_init(b);
	ewah_init(d);
	for (i = 0; i < 40000; i += 1 + i % 97)
		ewah_set(a, i * 3);
	for (i = 0; i < 30000; i += 1 + i % 13)
		ewah_set(b, i * 5);
	for (i = 0; i < 500; i += 7)
		ewah_set(d, i);
	ewah_pad(d, 512);
	/* no room left: the next word needs an allocation */
	tight(a);
	tight(b);
	tight(d);
}

static int
same(const struct ewah *x, const struct ewah *y)
{
	return x->len == y->len && x->words == y->words &&
	    x->nbits == y->nbits &&
	    (x->len == 0 || memcmp(x->buf, y->buf, x->len * 8) == 0);
}

static int
sized(const struct ewah *x)
{
	return x->words == x->nbits / 64 + (x->nbits % 64 != 0);
}

static void
cleanup(struct ewah *a, struct ewah *b, struct ewah *d)
{
	ewah_free(a);
	ewah_free(b);
	ewah_free(d);
}

/*
 * Fail the n-th allocation, n = 0, 1, ... until the call succeeds.
 * On failure the target is unchanged.
 */
static void
run(const char *name, testfn fn, int alias)
{
	struct ewah a, b, d, sa, sb, sd, ra, rb, rd, *tgt, *ref;
	int n, r;

	for (n = 0; n < 1000; n++) {
		setup(&a, &b, &d);
		setup(&sa, &sb, &sd);
		setup(&ra, &rb, &rd);
		tgt = alias ? &a : &d;
		ref = alias ? &ra : &rd;
		if (fn(ref, &ra, &rb) == -1)
			abort();
		budget = n;
		r = fn(tgt, &a, &b);
		budget = -1;
		if (r == 0) {
			CHECK(same(tgt, ref));
			CHECK(sized(tgt));
		} else {
			CHECK(errno == ENOMEM);
			CHECK(same(&b, &sb));
			CHECK(alias || same(&a, &sa));
			CHECK(same(tgt, alias ? &sa : &sd));
			CHECK(sized(tgt));
		}
		cleanup(&a, &b, &d);
		cleanup(&sa, &sb, &sd);
		cleanup(&ra, &rb, &rd);
		if (r == 0)
			break;
	}
	printf("%-12s %d allocation(s) failed\n", name, n);
	if (n == 0)
		printf("%-12s never fails: not tested\n", name), fails++;
}

int
main(void)
{
	run("set", t_set, 0);
	run("pad", t_pad, 0);
	run("addword", t_addword, 0);
	run("append", t_append, 0);
	run("and", t_and, 0);
	run("or", t_or, 0);
	run("xor", t_xor, 0);
	run("andnot", t_andnot, 0);
	run("and a=a&b", t_and, 1);
	run("or a=a|b", t_or, 1);
	run("not", t_not, 0);
	run("not a=~a", t_not, 1);
	run("copy", t_copy, 0);
	run("read", t_read, 0);
	if (fails)
		printf("%d failed\n", fails);
	return fails != 0;
}
