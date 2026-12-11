// expect-error: variably modified type 'int (*)[*]' cannot have 'extern' linkage
int main(int argc, char **argv) { extern int (*p)[argc]; (void)argv; return 0; }
