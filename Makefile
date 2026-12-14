CXX = g++
CXXFLAGS = -std=c++11 -Wall -Wextra
SRC = src/main.cpp src/lexer.cpp src/parser.cpp src/semantic.cpp src/codegen.cpp src/optimize.cpp src/exegen.cpp src/linker.cpp

all: c2 runtime.o

c2: $(SRC) src/*.h
	$(CXX) $(CXXFLAGS) -o c2 $(SRC)

runtime.o: src/runtime.c
	cc -c src/runtime.c -o runtime.o

clean:
	rm -f c2 runtime.o tokens.txt first_follow.txt parse_table.txt trace.txt symbols.txt tac.txt tac_opt.txt opt1.txt opt2.txt program.c program.o program
