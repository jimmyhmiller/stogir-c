// expect-error: member 'x' has variably modified type 'int[*]'
int main(int argc, char **argv) { struct S { int x[argc]; } s; (void)argv; (void)s; return 0; }
