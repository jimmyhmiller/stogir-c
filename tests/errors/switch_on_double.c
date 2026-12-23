// expect-error: switch_on_double.c:2: error: 'switch' needs a value of integer type
int f(double v) { switch (v) { case 1: return 1; default: return 0; } }
