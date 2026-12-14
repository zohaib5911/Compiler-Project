# Compiler-Project

Lexer, table driven LL(1) parser, semantic analyzer, three address code generator, optimizers, executable generator and linker for the C2 language.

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
- `tac_opt.txt` the same code after the basic optimizations
- `opt1.txt` after optimizer 1 (inside basic blocks)
- `opt2.txt` after optimizer 2 (across the function)
- `program.c` the optimized code written as C, one line for each instruction
- `program.o` the object file of `program.c`
- `program` the executable, run it with `./program`

Exit code is 0 when the input is accepted, 2 for a lexical error, 3 for a syntax error, 4 for a semantic error and 5 when the executable cannot be built.

## Files

- `src/lexer.cpp` hardcoded lexical rules (keywords, comparison phrases, operators, literals, comments)
- `src/parser.cpp` the 154 numbered productions, FIRST/FOLLOW, table building and the parser loop
- `src/semantic.cpp` walks the parse tree, builds the symbol table and checks the semantic rules
- `src/codegen.cpp` walks the checked parse tree and emits three address code
- `src/optimize.cpp` the basic clean up, optimizer 1 and optimizer 2
- `src/exegen.cpp` turns `opt2.txt` into `program.c` and compiles it to `program.o`
- `src/linker.cpp` links `program.o` with `runtime.o` into `program`
- `src/runtime.c` the print and read functions every program uses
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

## Optimizations

`tac_opt.txt` repeats these simple passes until nothing changes:

- constant folding: `t1 = 16 * 2` becomes `t1 = 32`
- algebraic identities: `x + 0`, `x - 0`, `x * 1` and `x / 1` become `x`
- constant propagation: a temporary set once to a constant is replaced by that constant
- copy removal: a temporary used only by the next line is merged into it, so `t2 = x + 1` and `x = t2` become `x = x + 1`
- dead temporaries: a temporary that is never used is removed, unless it holds a call
- jumps: `if` on a constant becomes `goto` or is removed, a `goto` to the next line is removed, code after `goto` or `return` that no label reaches is removed, and unused labels are removed

## Optimizer 1

Works inside one basic block. A block ends at a label, a jump, a `return` or a call, and everything known is forgotten there.

- copy propagation: after `e = a`, a later `e + c` becomes `a + c`
- common subexpressions: a second `a * b` reuses the temporary that already holds it
- `x = x` is removed

## Optimizer 2

Works on the whole function.

- jump chaining: a jump to a `goto L` jumps straight to `L`
- branch flipping: `ifFalse x goto A`, `goto B`, `A:` becomes `if x goto B`
- unreachable code: code that no path from the start of the function reaches is removed
- dead stores: a variable that is never read anywhere loses its assignments, a call is kept for its effects

Both optimizers run the basic clean up again afterwards.

## Executable generator

Every instruction of `opt2.txt` becomes one line of C in `program.c`, then `cc -c` turns it into `program.o`.

```
x = y op z        ->  v_x = v_y op v_z;
if x goto L       ->  if (v_x) goto L;
ifFalse x goto L  ->  if (!v_x) goto L;
param a, param b, x = call f, 2  ->  v_x = v_f(v_a, v_b);
print x           ->  c2_print_int(v_x);
read x            ->  v_x = c2_read_int();
L1:               ->  L1:;
```

- every name gets a `v_` prefix so it never clashes with C, like a variable named `main` or `printf`
- the code generator remembers the type of every variable and temporary, so each one is declared with its type
- `globals:` becomes the function `c2_globals`, and `main` calls it before `asal`
- the exit code of the program is the value `asal` returns

## Linker

`make` also builds `runtime.o` from `src/runtime.c`, which holds the print and read functions. The linker joins `program.o` with that `runtime.o` into the executable `program`. `program.o` only names functions like `c2_print_int`, and the linker connects each name to its code in `runtime.o`.
