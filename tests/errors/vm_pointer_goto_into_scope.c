// expect-error: cannot jump from this goto statement to label 'inside': it enters the scope of a variably modified type
// clang-accepts: clang only checks jumps past VLA objects and typedefs; GCC rejects this, as C11 6.8.6.1p1 requires for any variably modified identifier
int main(int argc, char **argv) {
  (void)argv;
  goto inside;
  {
    int (*p)[argc] = 0;
  inside:
    return p != 0;
  }
}
