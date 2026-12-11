// expect-error: cannot jump from switch statement to this case label: it enters the scope of a variably modified type
int main(int argc, char **argv) {
  (void)argv;
  switch (argc) {
    int a[argc];
  case 1:
    a[0] = 1;
    return a[0];
  }
  return 0;
}
