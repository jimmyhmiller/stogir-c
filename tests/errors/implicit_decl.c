// expect-error: call to undeclared function 'undeclared_fn'; ISO C99 and later do not support implicit function declarations
// expect-error: call to undeclared function 'printf'
int main(void) { printf("hi\n"); return undeclared_fn(3); }
