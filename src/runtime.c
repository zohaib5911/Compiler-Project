#include <stdio.h>

void c2_print_int(int x) { printf("%d", x); }
void c2_print_double(double x) { printf("%g", x); }
void c2_print_char(char x) { printf("%c", x); }
void c2_print_string(const char* x) { printf("%s", x); }

int c2_read_int(void) { int x = 0; scanf("%d", &x); return x; }
double c2_read_double(void) { double x = 0; scanf("%lf", &x); return x; }
char c2_read_char(void) { char x = 0; scanf(" %c", &x); return x; }
