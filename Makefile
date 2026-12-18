# Makefile —— gem-match 构建脚本

CC       = gcc
CXX      = g++

# EGE 头文件与库（本机 D:\Dev-Cpp 自带 EGE 25.11）
EGE_INC  = -ID:/Dev-Cpp/MinGW64/include
EGE_LIB  = -LD:/Dev-Cpp/MinGW64/lib
EGE_LIBS = -lgraphics -lgdiplus -luuid -lmsimg32 -lgdi32 -limm32 -lole32 -loleaut32 -lwinmm

# C 源码：A、C 的模块 + 你的 log.c、game.c
C_SRCS   = src/board.c src/match.c src/queue.c src/undo.c src/log.c src/game.c
# B 的 view 文件
VIEW_SRC = src/view.c
# 程序入口
MAIN_SRC = src/main.c

CFLAGS   = -std=c99 -Wall -Wextra -g -Iinclude
# view 若改名为 view.cpp，这里会自动生效（见下方说明）
CXXFLAGS = -std=c++11 -Wall -Wextra -g -Iinclude $(EGE_INC)

EXE      = gem-match.exe

# 判断 view 是 .c 还是 .cpp
ifeq ($(wildcard src/view.cpp),src/view.cpp)
    VIEW_OBJ = src/view.o
    VIEW_CXX = $(CXX) $(CXXFLAGS)
else
    VIEW_OBJ = src/view.o
    VIEW_CXX = $(CC) $(CFLAGS) $(EGE_INC)
endif

COBJS = $(C_SRCS:.c=.o) $(MAIN_SRC:.c=.o)
OBJS  = $(COBJS) $(VIEW_OBJ)

all: $(EXE)

$(EXE): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(EGE_LIB) $(EGE_LIBS)

# 普通 C 文件
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# view 文件：如果文件是 view.cpp 就用 g++ 编译，否则按 C 编译
src/view.o: $(VIEW_SRC)
	$(VIEW_CXX) -c $(VIEW_SRC) -o $@

clean:
	rm -f src/*.o $(EXE)

run: $(EXE)
	./$(EXE)

.PHONY: all clean run