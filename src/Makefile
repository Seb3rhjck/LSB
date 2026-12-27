# Makefile de lyc2lsb. Requiere clang (Termux) o gcc.
CC      = clang
CSTD    = -std=c99
WARN    = -Wall -Wextra -pedantic
CFLAGS  = $(CSTD) $(WARN) -O2 -I.
LIBS    = -lm

TARGET  = lyc2lsb
SRCS    = main.c lexer.c string_table.c ast.c parser.c unroll.c eval.c emit.c measure.c
OBJS    = $(SRCS:.c=.o)

.PHONY: all clean test

all: $(TARGET)

lexer_hash.h: ../bootstrap/gen_lex_hash.c
	cd ../bootstrap && $(CC) $(CSTD) $(WARN) -o gen_lex_hash gen_lex_hash.c
	cd ../bootstrap && ./gen_lex_hash
	mv ../bootstrap/lexer_hash.h .

lexer.o: lexer.c lexer.h lexer_hash.h
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LIBS)

clean:
	rm -f $(TARGET) *.o test_*

test: $(TARGET)
	sh ../tests/run.sh
	sh ../tests/parity.sh
