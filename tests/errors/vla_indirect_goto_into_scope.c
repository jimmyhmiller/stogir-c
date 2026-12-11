// expect-error: cannot jump from this indirect goto statement to label 'inside': it enters the scope of a variably modified type
int main(int argc, char **argv) {
  (void)argv;
  void *target = &&inside;
  goto *target;
  {
    int a[argc];
  inside:
    a[0] = 1;
    return a[0];
  }
}
