// expect-error: incompatible pointer to integer conversion from 'int *' to 'int'
static int g;
int f(void) { return &g; }
int main(void) { return f(); }
