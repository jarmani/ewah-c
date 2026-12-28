# ewah

An ISC rewrite of
[lemire/EWAHBoolArray](https://github.com/lemire/EWAHBoolArray) in C supporting
64 bits words only.

1. Make it work
2. Make it right <- YOU ARE HERE
3. Make it fast

No speed-ups for now so it is about 2 to 3 times slower than upstream on and,
or, xor and andcount (3.7 at worst), 1.3 to 1.5 times on not, on par on count.

## API

The library is `ewah.c` and `ewah.h`

| Functions | Notes |
|---|---|
| `ewah_init`, `ewah_free`, `ewah_clear`, `ewah_copy` | |
| `ewah_set` | in increasing order only, `EINVAL` otherwise |
| `ewah_get`, `ewah_count`, `ewah_addword`, `ewah_pad`, `ewah_append` | |
| `ewah_and`, `ewah_or`, `ewah_xor`, `ewah_andnot`, `ewah_not` | `dst` may be an operand |
| `ewah_andcount`, `ewah_orcount`, `ewah_xorcount`, `ewah_andnotcount` | bits of the result, without building it |
| `ewah_equal`, `ewah_intersects` | `ewah_equal` ignores the size in bits |
| `ewah_iter_init`, `ewah_iter_next`, `ewah_iter_word` | set bits or words; do not mix both on one iterator |
| `ewah_size`, `ewah_write`, `ewah_read` | bytes used, 0 on error |

Functions returning `int` give 0, or -1 with `errno` set and the bitmap
unchanged.

## Design

One reader, one builder, and one `merge()` for the four binary
operations and their counts. Bitmaps are always in canonical form: the
one the builder gives for a sequence of words. Results go to a new
buffer that replaces `dst` on success.

## Differences with upstream

- The result of a binary operation has the size of the larger operand
- `ewah_addword` counts `nbits` from the start of the new word, upstream
  from the current size
- `ewah_read` without the size in bits takes words * 64, upstream 0
- `ewah_read` refuses files with more words than their size in bits,
  with bits set past it, or with 2^32 words or more missing
- No 16/32-bit words, raw iterator, BoolArray or statistics

## Tests

On OpenBSD:

    cd tests && make regress

It clones upstream, then runs:

- `ctest`: edge cases and corrupt input
- `failtest`: every allocation failing in turn
- `unit`: upstream's unit tests, on a C++ shim (`compat/`)
- `difftest`: random bitmaps, output and files compared with upstream

`REALDATA=yes` adds upstream's `testRealData` (374 MB to fetch).