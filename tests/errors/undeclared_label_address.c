// expect-error: use of undeclared label 'nowhere'
int main(void) {
  void *p = &&nowhere;
  (void)p;
  return 0;
}
