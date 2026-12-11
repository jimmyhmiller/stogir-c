// expect-error: variable-sized object 'a' may not be initialized
int main(int argc, char **argv) { int a[argc] = {1}; (void)argv; return a[0]; }
