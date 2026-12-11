// expect-error: incompatible integer to pointer conversion from 'int' to 'int *'
// expect-error: incompatible integer to pointer conversion from 'int' to 'char *'
void take(char *p);
int main(void) { int *p = 5; take(42); return 0; }
