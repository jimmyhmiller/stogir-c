// At -O0 these locals are kept in registers. A debugger is to find them there, and in
// every caller's frame, where the functions called since have saved them.
static int leaf(int *a, int n, double scale) {
  int total = 0;
  unsigned char tiny = 250;
  double sum = 0.5;
  long long big = -7000000000LL;
  for (int i = 0; i < n; i++) {
    int twice = a[i] * 2;
    total += twice;
    tiny++;
    sum += twice * scale; /* inspect */
  }
  return total + tiny + (int)sum + (int)(big >> 32);
}

static int middle(int *a, int depth) {
  int kept = depth * 11, other = depth + 100;
  long long wide = 5000000000LL + depth;
  if (depth == 0) return leaf(a, 4, 1.5);
  return middle(a, depth - 1) + kept + other + (int)(wide & 3);
}

int main(void) {
  int a[4] = {1, 2, 3, 4};
  int answer = 42;
  answer += middle(a, 3);
  return answer != 722;
}
