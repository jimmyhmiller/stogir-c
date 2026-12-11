// expect-error: compound literal has variable-size type 'int[*]'
int main(int argc, char **argv) { int *p = (int[argc]){1}; (void)argv; return p[0]; }
