UPSTREAM=	https://github.com/lemire/EWAHBoolArray.git
UPREV=		a6a28d2f5a9cdda13f9cffa439e58a68646894d5
UP=		upstream

CC?=		cc
CXX?=		c++
WARN=		-Wall -Wextra -Wshadow -Wpointer-arith -Wsign-compare
CFLAGS+=	-O2 -g ${WARN} -Wstrict-prototypes -Wmissing-prototypes -Werror
CXXFLAGS+=	-O2 -g -std=c++11

PROGS=		ctest failtest unit difftest difftest-up

all: regress

# tests/data/bitmap_dumps (374 MB) only with REALDATA=yes
${UP}:
	rm -rf ${UP}.tmp
	git clone -q --no-checkout ${UPSTREAM} ${UP}.tmp
.if !defined(REALDATA)
	git -C ${UP}.tmp sparse-checkout set --no-cone '/*' '!/tests/data/bitmap_dumps/'
.endif
	git -C ${UP}.tmp checkout -q ${UPREV}
	mv ${UP}.tmp ${UP}

unit.cpp: ${UP} unit.awk
	awk -f unit.awk ${UP}/tests/unit.cpp > $@

ewah.o: ../ewah.c ../ewah.h
	${CC} ${CFLAGS} -c ../ewah.c

ctest: ctest.c ewah.o
	${CC} ${CFLAGS} -o $@ ctest.c ewah.o

ewah-fail.o: ../ewah.c ../ewah.h
	${CC} ${CFLAGS} -Dreallocarray=fail_reallocarray -c -o $@ ../ewah.c

failtest: failtest.c ewah-fail.o
	${CC} ${CFLAGS} -o $@ failtest.c ewah-fail.o

difftest: difftest.c gen.h ewah.o
	${CC} ${CFLAGS} -o $@ difftest.c ewah.o

unit: unit.cpp compat/ewah/ewah.h ewah.o
	${CXX} ${CXXFLAGS} -Icompat -I${UP}/include -o $@ unit.cpp ewah.o

difftest-up: ${UP} difftest-up.cpp gen.h
	${CXX} ${CXXFLAGS} -I${UP}/include -o $@ difftest-up.cpp

regress: ${PROGS}
	./ctest
	./failtest > failtest.log || { cat failtest.log; false; }
	./unit ${UP}/tests/data/ > unit.log 2>&1 || { tail -20 unit.log; false; }
	tail -1 unit.log
	./difftest-up -w up.bin > up.out
	./difftest -r up.bin -w our.bin > our.out
	./difftest-up -r our.bin > /dev/null
	diff -u up.out our.out

bench: bench.c bench-up.cpp ewah.o ${UP}
	${CC} ${CFLAGS} -o $@ bench.c ewah.o
	${CXX} ${CXXFLAGS} -I${UP}/include -o bench-up bench-up.cpp
	@echo "== ours"; ./bench; echo "== upstream"; ./bench-up

clean:
	rm -f ${PROGS} bench bench-up *.o unit.cpp unit.log *.out *.bin *.orig *.log

distclean: clean
	rm -rf ${UP} ${UP}.tmp

.PHONY: all regress clean distclean
