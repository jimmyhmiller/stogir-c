// expect-error: cannot assign: 'struct S' has a const-qualified member
// expect-error: cannot assign: read-only location of type 'const int'
struct S { const int id; int v; };
int main(void) {
  struct S a = {1, 2}, b = {3, 4};
  a = b;
  const struct S c = {5, 6};
  c.v = 1;
  return 0;
}
