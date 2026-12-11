// expect-error: tentative definition of variable 'g' has incomplete type 'struct never'
struct never g;
int main(void) { return 0; }
