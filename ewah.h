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

#ifndef EWAH_H
#define EWAH_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * EWAH compressed bitmap, 64-bit words. The buffer is a sequence of
 * marker words, each followed by its literal words. A marker holds
 * the bit of a run of clean words (bit 0), the length of the run
 * (bits 1-32) and the number of literal words that follow (bits 33-63).
 */
struct ewah {
	uint64_t	*buf;
	size_t		 len;		/* words used in buf */
	size_t		 cap;
	size_t		 rlw;		/* index of the last marker */
	uint64_t	 words;		/* uncompressed words */
	uint64_t	 nbits;		/* size in bits */
};

struct ewah_iter {
	const uint64_t	*p, *end;
	uint64_t	 run, lit;	/* left in the current marker */
	uint64_t	 pos;		/* index of the next word */
	uint64_t	 w;		/* bits left in the current word */
	int		 bit;
};

#define EWAH_INITIALIZER	{ NULL, 0, 0, 0, 0, 0 }

void	 ewah_init(struct ewah *);
void	 ewah_free(struct ewah *);
void	 ewah_clear(struct ewah *);
int	 ewah_copy(struct ewah *, const struct ewah *);

int	 ewah_set(struct ewah *, uint64_t);
int	 ewah_get(const struct ewah *, uint64_t);
int	 ewah_addword(struct ewah *, uint64_t, unsigned int);
int	 ewah_pad(struct ewah *, uint64_t);
int	 ewah_append(struct ewah *, const struct ewah *);
uint64_t ewah_count(const struct ewah *);

int	 ewah_and(struct ewah *, const struct ewah *, const struct ewah *);
int	 ewah_or(struct ewah *, const struct ewah *, const struct ewah *);
int	 ewah_xor(struct ewah *, const struct ewah *, const struct ewah *);
int	 ewah_andnot(struct ewah *, const struct ewah *, const struct ewah *);
int	 ewah_not(struct ewah *, const struct ewah *);
uint64_t ewah_andcount(const struct ewah *, const struct ewah *);
uint64_t ewah_orcount(const struct ewah *, const struct ewah *);
uint64_t ewah_xorcount(const struct ewah *, const struct ewah *);
uint64_t ewah_andnotcount(const struct ewah *, const struct ewah *);
int	 ewah_equal(const struct ewah *, const struct ewah *);
int	 ewah_intersects(const struct ewah *, const struct ewah *);

void	 ewah_iter_init(struct ewah_iter *, const struct ewah *);
int	 ewah_iter_next(struct ewah_iter *, uint64_t *);
int	 ewah_iter_word(struct ewah_iter *, uint64_t *);

size_t	 ewah_size(const struct ewah *, int);
size_t	 ewah_write(const struct ewah *, void *, size_t, int);
size_t	 ewah_read(struct ewah *, const void *, size_t, int);

#ifdef __cplusplus
}
#endif

#endif /* EWAH_H */
