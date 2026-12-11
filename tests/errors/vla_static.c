// expect-error: variable length array 'a' cannot have static or thread storage duration
int main(int argc, char **argv) { static int a[argc]; (void)argv; return 0; }
