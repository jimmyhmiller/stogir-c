// expect-error: void value used where 'int' is required
void v(void);
int main(void) { int x = v(); return x; }
