# Compiler-Project

Lexer, table driven LL(1) parser, semantic analyzer and three address code generator for the C2 language.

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
- `tac.txt` three address code, written only when the program has no errors

Exit code is 0 when the input is accepted, 2 for a lexical error, 3 for a syntax error and 4 for a semantic error.

## Files

- `src/lexer.cpp` hardcoded lexical rules (keywords, comparison phrases, operators, literals, comments)
- `src/parser.cpp` the 154 numbered productions, FIRST/FOLLOW, table building and the parser loop
- `src/semantic.cpp` walks the parse tree, builds the symbol table and checks the semantic rules
- `src/codegen.cpp` walks the checked parse tree and emits three address code
- `src/main.cpp` reads the input file and writes the output files


## Three address code

Temporaries are `t1, t2, ...` and labels are `L1, L2, ...`. A variable that shadows another one gets a number, like `x_2`.

```
x = y op z        x = op y         x = y
x = a[i]          a[i] = x         x = &a[i]
goto L            if x goto L      ifFalse x goto L
param x           x = call f, n    call f, n
return x          read x           print x
x = (type) y
```

Global variables are set up under `globals:` and every function starts with `func name(params):` and ends with `end_func`. Arrays use element offsets, so `a[i][j]` of `int a[3][4]` is `a[i * 4 + j]`. `aur` and `ya` jump as soon as the answer is known.
