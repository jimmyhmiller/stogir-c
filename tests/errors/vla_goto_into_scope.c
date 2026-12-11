// expect-error: cannot jump from this goto statement to label 'inside': it enters the scope of a variably modified type
int main(int argc, char **argv) {
  (void)argv;
  goto inside;
  {
    int a[argc];
  inside:
    a[0] = 1;
    return a[0];
  }
}
