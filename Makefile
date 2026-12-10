CXX = g++
CXXFLAGS = -std=c++11 -Wall -Wextra

c2: src/main.cpp src/lexer.cpp src/parser.cpp src/semantic.cpp src/codegen.cpp src/optimize.cpp src/lexer.h src/parser.h src/semantic.h src/codegen.h src/optimize.h
	$(CXX) $(CXXFLAGS) -o c2 src/main.cpp src/lexer.cpp src/parser.cpp src/semantic.cpp src/codegen.cpp src/optimize.cpp

clean:
	rm -f c2 tokens.txt first_follow.txt parse_table.txt trace.txt symbols.txt tac.txt tac_opt.txt opt1.txt opt2.txt
