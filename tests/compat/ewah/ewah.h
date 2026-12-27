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
 * The EWAHBoolArray<uint64_t> interface on top of the C library, enough
 * to build the upstream unit tests. BoolArray comes from upstream.
 */

#ifndef EWAH_COMPAT_H
#define EWAH_COMPAT_H

#include <cerrno>
#include <cstdarg>
#include <cstring>
#include <iostream>
#include <iterator>
#include <new>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <stddef.h>
#include <stdint.h>

#include "ewah/boolarray.h"

/* struct ewah would clash with namespace ewah */
namespace ewah_c {
#include "../../../ewah.h"
}

namespace ewah {

inline void
check(int r)
{
	if (r == -1) {
		if (errno == EINVAL)
			throw std::invalid_argument("ewah");
		throw std::bad_alloc();
	}
}

template <class uword> class EWAHBoolArraySetBitForwardIterator {
public:
	typedef std::forward_iterator_tag iterator_category;
	typedef size_t value_type;
	typedef ptrdiff_t difference_type;
	typedef const size_t *pointer;
	typedef const size_t &reference;

	EWAHBoolArraySetBitForwardIterator() : done(true), cur(0) {}
	explicit EWAHBoolArraySetBitForwardIterator(const ewah_c::ewah *e)
	{
		ewah_c::ewah_iter_init(&it, e);
		advance();
	}
	size_t operator*() const { return cur; }
	EWAHBoolArraySetBitForwardIterator &operator++()
	{
		advance();
		return *this;
	}
	EWAHBoolArraySetBitForwardIterator operator++(int)
	{
		EWAHBoolArraySetBitForwardIterator o = *this;
		advance();
		return o;
	}
	bool operator==(const EWAHBoolArraySetBitForwardIterator &o) const
	{
		return done == o.done && (done || cur == o.cur);
	}
	bool operator!=(const EWAHBoolArraySetBitForwardIterator &o) const
	{
		return !(*this == o);
	}

private:
	void advance()
	{
		uint64_t b = 0;

		done = !ewah_c::ewah_iter_next(&it, &b);
		cur = b;
	}
	ewah_c::ewah_iter it;
	bool done;
	size_t cur;
};

template <class uword> class EWAHBoolArrayIterator {
public:
	explicit EWAHBoolArrayIterator(const ewah_c::ewah *e)
	{
		ewah_c::ewah_iter_init(&it, e);
		more = ewah_c::ewah_iter_word(&it, &w);
	}
	bool hasNext() const { return more; }
	uword next()
	{
		uword r = w;

		more = ewah_c::ewah_iter_word(&it, &w);
		return r;
	}

private:
	ewah_c::ewah_iter it;
	uint64_t w;
	bool more;
};

template <class uword = uint64_t> class EWAHBoolArray {
	static_assert(sizeof(uword) == 8, "64-bit words only");

public:
	enum { wordinbits = 64 };
	typedef EWAHBoolArraySetBitForwardIterator<uword> const_iterator;

	EWAHBoolArray() { ewah_c::ewah_init(&e); }
	EWAHBoolArray(const EWAHBoolArray &o)
	{
		ewah_c::ewah_init(&e);
		check(ewah_c::ewah_copy(&e, &o.e));
	}
	EWAHBoolArray(EWAHBoolArray &&o) : e(o.e) { ewah_c::ewah_init(&o.e); }
	~EWAHBoolArray() { ewah_c::ewah_free(&e); }
	EWAHBoolArray &operator=(const EWAHBoolArray &o)
	{
		check(ewah_c::ewah_copy(&e, &o.e));
		return *this;
	}
	EWAHBoolArray &operator=(EWAHBoolArray &&o)
	{
		std::swap(e, o.e);
		return *this;
	}

	static EWAHBoolArray bitmapOf(size_t n, ...)
	{
		EWAHBoolArray a;
		va_list ap;

		va_start(ap, n);
		for (size_t i = 0; i < n; i++)
			a.set(static_cast<size_t>(va_arg(ap, int)));
		va_end(ap);
		return a;
	}

	bool set(size_t i)
	{
		if (ewah_c::ewah_set(&e, i) == 0)
			return true;
		if (errno == ENOMEM)
			throw std::bad_alloc();
		return false;
	}
	bool get(size_t i) const { return ewah_c::ewah_get(&e, i); }
	bool empty() const { return ewah_c::ewah_count(&e) == 0; }
	void reset() { ewah_c::ewah_clear(&e); }
	void trim() {}
	void swap(EWAHBoolArray &x) { std::swap(e, x.e); }
	size_t addWord(uword w, uint32_t nbits = 64)
	{
		check(ewah_c::ewah_addword(&e, w, nbits));
		return 1;
	}
	size_t sizeInBits() const { return e.nbits; }
	size_t sizeInBytes() const { return e.len * sizeof(uword); }
	size_t bufferSize() const { return e.len; }
	void setSizeInBits(size_t n)
	{
		if (n > e.nbits)
			check(ewah_c::ewah_pad(&e, n));
		else if ((n + 63) / 64 == e.words)
			e.nbits = n;
		else
			throw std::invalid_argument("setSizeInBits");
	}
	size_t padWithZeroes(size_t n)
	{
		check(ewah_c::ewah_pad(&e, n));
		return 0;
	}
	void makeSameSize(EWAHBoolArray &a)
	{
		if (a.e.nbits < e.nbits)
			a.padWithZeroes(e.nbits);
		else if (e.nbits < a.e.nbits)
			padWithZeroes(a.e.nbits);
	}
	size_t numberOfOnes() const { return ewah_c::ewah_count(&e); }

#define EWAH_OP(name, cname, sym)					\
	void name(const EWAHBoolArray &a, EWAHBoolArray &c) const	\
	{								\
		check(ewah_c::cname(&c.e, &e, &a.e));				\
	}								\
	EWAHBoolArray name(const EWAHBoolArray &a) const		\
	{								\
		EWAHBoolArray c;					\
		name(a, c);						\
		return c;						\
	}								\
	EWAHBoolArray operator sym(const EWAHBoolArray &a) const	\
	{								\
		return name(a);						\
	}								\
	size_t name##count(const EWAHBoolArray &a) const		\
	{								\
		return ewah_c::cname##count(&e, &a.e);				\
	}
	EWAH_OP(logicaland, ewah_and, &)
	EWAH_OP(logicalor, ewah_or, |)
	EWAH_OP(logicalxor, ewah_xor, ^)
	EWAH_OP(logicalandnot, ewah_andnot, -)
#undef EWAH_OP

	bool intersects(const EWAHBoolArray &a) const
	{
		return ewah_c::ewah_intersects(&e, &a.e);
	}
	void logicalnot(EWAHBoolArray &x) const { check(ewah_c::ewah_not(&x.e, &e)); }
	EWAHBoolArray logicalnot() const
	{
		EWAHBoolArray x;
		logicalnot(x);
		return x;
	}
	void inplace_logicalnot() { check(ewah_c::ewah_not(&e, &e)); }
	void append(const EWAHBoolArray &x) { check(ewah_c::ewah_append(&e, &x.e)); }

	bool operator==(const EWAHBoolArray &x) const
	{
		return ewah_c::ewah_equal(&e, &x.e);
	}
	bool operator!=(const EWAHBoolArray &x) const { return !(*this == x); }
	bool operator==(const BoolArray<uword> &x) const
	{
		return toBoolArray() == x;
	}
	bool operator!=(const BoolArray<uword> &x) const
	{
		return toBoolArray() != x;
	}

	const_iterator begin() const { return const_iterator(&e); }
	const_iterator end() const { return const_iterator(); }
	EWAHBoolArrayIterator<uword> uncompress() const
	{
		return EWAHBoolArrayIterator<uword>(&e);
	}
	template <class container>
	void appendSetBits(container &out, size_t offset = 0) const
	{
		for (const_iterator i = begin(); i != end(); ++i)
			out.push_back(*i + offset);
	}
	std::vector<size_t> toArray() const
	{
		std::vector<size_t> v;

		appendSetBits(v);
		return v;
	}
	std::vector<size_t> toVector() const { return toArray(); }
	BoolArray<uword> toBoolArray() const
	{
		BoolArray<uword> b(e.nbits);
		EWAHBoolArrayIterator<uword> i = uncompress();

		for (size_t k = 0; i.hasNext(); k++)
			b.setWord(k, i.next());
		return b;
	}

	size_t sizeOnDisk(bool withbits = true) const
	{
		return ewah_c::ewah_size(&e, withbits);
	}
	size_t write(char *out, size_t cap, bool withbits = true) const
	{
		return ewah_c::ewah_write(&e, out, cap, withbits);
	}
	size_t write(std::ostream &out, bool withbits = true) const
	{
		std::vector<char> b(sizeOnDisk(withbits));

		ewah_c::ewah_write(&e, b.data(), b.size(), withbits);
		out.write(b.data(), static_cast<std::streamsize>(b.size()));
		return b.size();
	}
	size_t read(const char *in, size_t cap, bool withbits = true)
	{
		return ewah_c::ewah_read(&e, in, cap, withbits);
	}
	size_t read(std::istream &in, bool withbits = true)
	{
		size_t hdr = withbits ? 16 : 8;
		std::vector<char> b(hdr);
		uint64_t n;

		in.read(b.data(), static_cast<std::streamsize>(hdr));
		memcpy(&n, b.data() + hdr - 8, 8);
		b.resize(hdr + 8 * n);
		in.read(b.data() + hdr, static_cast<std::streamsize>(8 * n));
		if (ewah_c::ewah_read(&e, b.data(), b.size(), withbits) == 0)
			throw std::runtime_error("ewah_read");
		return b.size();
	}

	operator std::string() const
	{
		std::stringstream ss;

		ss << *this;
		return ss.str();
	}
	friend std::ostream &operator<<(std::ostream &out,
	    const EWAHBoolArray &a)
	{
		out << "{";
		for (const_iterator i = a.begin(); i != a.end();) {
			out << *i;
			if (++i != a.end())
				out << ",";
		}
		return out << "}";
	}
	void printout(std::ostream &o = std::cout) { toBoolArray().printout(o); }
	void debugprintout() const {}

private:
	ewah_c::ewah e;
};

template <class uword>
void
fast_logicalor_tocontainer(size_t n, const EWAHBoolArray<uword> **in,
    EWAHBoolArray<uword> &c)
{
	c.reset();
	for (size_t i = 0; i < n; i++)
		c = c.logicalor(*in[i]);
}

template <class uword>
EWAHBoolArray<uword>
fast_logicalor(size_t n, const EWAHBoolArray<uword> **in)
{
	EWAHBoolArray<uword> c;

	fast_logicalor_tocontainer(n, in, c);
	return c;
}

} /* namespace ewah */

#endif /* EWAH_COMPAT_H */
