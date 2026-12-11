// expect-error: cannot jump from this goto statement to label 'inside': it enters the scope of a variably modified type
int main(int argc, char **argv) {
  (void)argv;
  goto inside;
  {
    typedef int row[argc];
  inside:
    return (int)sizeof(row);
  }
}
