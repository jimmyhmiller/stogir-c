// expect-error: cannot assign: read-only location of type 'const char'
// expect-error: cannot increment: read-only location of type 'const int'
struct P { int n; };
void f(const char *s, const struct P *p) { s[0] = 'x'; p->n++; }
int main(void) { return 0; }
