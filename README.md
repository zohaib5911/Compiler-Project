# Compiler-Project

Lexer, table driven LL(1) parser and semantic analyzer for the C2 language.

## Build and run

```
make
./c2 program.c2
```

The program writes these files in the current folder:

- `tokens.txt` token stream, one `lexeme = TOKEN` per line
- `first_follow.txt` FIRST and FOLLOW sets of every non-terminal
- `parse_table.txt` LL(1) table, cells are production numbers and `-` is an error
- `trace.txt` parsing trace as `Stack | Input | Action`
- `symbols.txt` symbol table with name, kind, type, scope, level and line

Exit code is 0 when the input is accepted, 2 for a lexical error, 3 for a syntax error and 4 for a semantic error.

## Files

- `src/lexer.cpp` hardcoded lexical rules (keywords, comparison phrases, operators, literals, comments)
- `src/parser.cpp` the 154 numbered productions, FIRST/FOLLOW, table building and the parser loop
- `src/semantic.cpp` walks the parse tree, builds the symbol table and checks the semantic rules
- `src/main.cpp` reads the input file and writes the output files

