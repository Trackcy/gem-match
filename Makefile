# Makefile —— gem-match 构建脚本

CC       = gcc
CFLAGS   = -std=c99 -Wall -Wextra -g -Iinclude
LDFLAGS  = -lgdi32 -luser32 -lwinmm

SRCS = src/board.c src/match.c src/queue.c src/undo.c src/log.c \
       src/game.c src/view.c src/main.c
OBJS = $(SRCS:.c=.o)
EXE  = gem-match.exe

all: $(EXE)

$(EXE): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f src/*.o $(EXE)

run: $(EXE)
	./$(EXE)

.PHONY: all clean run