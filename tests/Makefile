CC?=		cc
WARN=		-Wall -Wextra -Wshadow -Wpointer-arith -Wsign-compare
CFLAGS+=	-O2 -g ${WARN} -Wstrict-prototypes -Wmissing-prototypes -Werror

PROGS=		ctest

all: regress

ewah.o: ../ewah.c ../ewah.h
	${CC} ${CFLAGS} -c ../ewah.c

ctest: ctest.c ewah.o
	${CC} ${CFLAGS} -o $@ ctest.c ewah.o

regress: ${PROGS}
	./ctest

clean:
	rm -f ${PROGS} *.o *.orig *.log

.PHONY: all regress clean
