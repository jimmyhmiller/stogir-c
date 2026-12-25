// Each function and variable in a section of its own, so that a link with --gc-sections drops `unused`,
// what only it uses, and the variables nothing uses.
extern int printf(const char *, ...);

int numbers[3] = {1, 2, 3};
const int fixed[2] = {10, 20};
int empty[8];
static int counter = 5;
int *const to_number = &numbers[1];
_Thread_local int each = 7;
_Thread_local int each_empty;
__attribute__((section("elsewhere"))) int placed(int x) { return x + 1; }

__attribute__((used, retain)) static const char kept_for_retain[] = "v1";
__attribute__((used, retain)) static int kept_function(void) { return 3; }

int dropped_data[100] = {1};
int dropped_empty[100];
__attribute__((noinline)) int only_unused(int x) { return x * 3 + dropped_data[x & 7]; }
int unused(int x) { return only_unused(x) + dropped_empty[x & 7]; }

__attribute__((noinline)) static int table(int x) {
  switch (x) {
    case 0: return numbers[2];
    case 1: return fixed[1];
    case 2: return *to_number + empty[3];
    case 3: return ++counter;
    case 4: return each + each_empty;
    case 5: return placed(x);
  }
  return -1;
}

int main(void) {
  int (*volatile by_address)(int) = table;
  for (int i = 0; i < 7; i++) printf("%d ", by_address(i));
  printf("%s\n", counter == 6 ? "ok" : "wrong");
  return 0;
}
