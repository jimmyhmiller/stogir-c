// expect-error: cannot assign: read-only location of type 'const int'
const int k = 3;
int main(void) { k = 4; return 0; }
