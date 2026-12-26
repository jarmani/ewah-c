CC?=		cc
WARN=		-Wall -Wextra -Wshadow -Wpointer-arith -Wsign-compare
CFLAGS+=	-O2 -g ${WARN} -Wstrict-prototypes -Wmissing-prototypes -Werror

PROGS=		ctest failtest

all: regress

ewah.o: ../ewah.c ../ewah.h
	${CC} ${CFLAGS} -c ../ewah.c

ctest: ctest.c ewah.o
	${CC} ${CFLAGS} -o $@ ctest.c ewah.o

ewah-fail.o: ../ewah.c ../ewah.h
	${CC} ${CFLAGS} -Dreallocarray=fail_reallocarray -c -o $@ ../ewah.c

failtest: failtest.c ewah-fail.o
	${CC} ${CFLAGS} -o $@ failtest.c ewah-fail.o

regress: ${PROGS}
	./ctest
	./failtest > failtest.log || { cat failtest.log; false; }

clean:
	rm -f ${PROGS} *.o *.orig *.log

.PHONY: all regress clean
