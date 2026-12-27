# Copyright (c) 2026 Jonathan Armani <armani@openbsd.org>
#
# Permission to use, copy, modify, and distribute this software for any
# purpose with or without fee is hereby granted, provided that the above
# copyright notice and this permission notice appear in all copies.
#
# THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
# WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
# MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
# ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
# WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
# ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
# OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

# Upstream's tests/unit.cpp for 64-bit words only: drop the 16/32-bit
# calls in main(), the RunningLengthWord test and the debug operator<<
# on the raw iterator, use uint64_t where uint32_t bitmaps are named.

# skip 1: a function, up to its closing brace and the blank line after
skip == 1 { if ($0 == "}") skip = 2; next }
skip == 2 { skip = 0; if ($0 == "") next }
# skip 3: a test call in main()
skip == 3 { if ($0 == "  }") skip = 0; next }

held != "" {
	if ($0 ~ /^std::ostream &operator<<\(std::ostream &os, const EWAHBoolArray<uword> &ba\)/) {
		held = ""
		skip = 1
		next
	}
	print held
	held = ""
}
/^template <class uword>$/ { held = $0; next }
/^template <class uword> bool testRunningLengthWord\(\)/ { skip = 1; next }
/^  if \(![A-Za-z0-9_]+<uint(16|32)_t>\(.*\)\) \{$/ { skip = 3; next }
/^  if \(!testRunningLengthWord</ { skip = 3; next }
{
	gsub(/EWAHBoolArray<uint32_t>/, "EWAHBoolArray<uint64_t>")
	gsub(/EWAHBoolArrayIterator<uint32_t>/, "EWAHBoolArrayIterator<uint64_t>")
	print
}
