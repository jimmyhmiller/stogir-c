// expect-error: incompatible pointer to integer conversion from 'char *' to 'int'
// expect-error: incompatible pointer to integer conversion from 'int *' to 'long'
int main(void) { int x = "hello"; long l; l = &x; return x; }
