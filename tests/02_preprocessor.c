// Test 02: ISO C11 Preprocessor (phases 1-4):
//   - trigraphs, line splicing, object/function/variadic macros
//   - Prosser hide-set self-referential & mutually recursive macros
//   - # stringification, ## token pasting, GNU ,##__VA_ARGS__
//   - #if / #elif 64-bit signed/unsigned, defined, __has_include, _Pragma

#define ADD(a, b) ((a) + (b))
#define STR(x) #x
#define XSTR(x) STR(x)
#define CAT(a, b) a ## b
#define XCAT(a, b) CAT(a, b)
#define VAL 42

// Self-referential & mutually recursive macros (C11 6.10.3.4): must NOT infinite loop!
static int self_fn(void) {
  int self = 5;
  int ping = 100;
#define self (10 + self)
#define ping(x) (1 + pong(x))
#define pong(x) (2 + ping(x))
  int r = self;
  int p = ping;
#undef self
#undef ping
#undef pong
  return r + p;
}

// Variadic macros & GNU comma elision
#define SUM3(a, ...) sum_impl(a, ##__VA_ARGS__, 0, 0)
static int sum_impl(int a, int b, int c, ...) { return a + b + c; }

#define PAIR(x) x+x
#define VLIST(head, ...) (head, ##__VA_ARGS__)
#define NEST(...) VLIST(0, ##__VA_ARGS__)
#define PASS_L(x) PASS_R(x)
#define PASS_R(x) PASS_L(x)

// Line splicing
#define SPLICED(x) \
  ((x) * \
   3)

// #if arithmetic with unsigned 64-bit and defined
#if defined(VAL) && (VAL == 42) && (0xffffffffffffffffULL > 1) && (-1 < 0)
#define COND_OK 1
#else
#define COND_OK 0
#endif

#if 0
#define WRONG 999
#elif 1 + 2 * 3 == 7
#define ELIF_OK 1
#else
#define ELIF_OK 0
#endif

#if __has_include(<stdint.h>) && !__has_include(<nonexistent_stogir_hdr_xyz.h>)
#define HAS_INC_OK 1
#else
#define HAS_INC_OK 0
#endif

static int str_eq(const char *a, const char *b) {
  while (*a && *b) {
    if (*a != *b) return 0;
    a++; b++;
  }
  return *a == *b;
}

int main(void) {
  if (!COND_OK || !ELIF_OK || !HAS_INC_OK) return 1;
  if (ADD(10, 20) != 30) return 2;
  if (SPLICED(7) != 21) return 3;

  // Stringification & expansion order
  if (!str_eq(STR(VAL), "VAL")) return 4;
  if (!str_eq(XSTR(VAL), "42")) return 5;
  if (!str_eq(STR(a   +   b), "a + b")) return 6;

  // Token pasting
  int XCAT(var_, VAL) = 77;
  if (var_42 != 77) return 7;

  // Self-referential macro expands once and leaves inner `self` as identifier
  if (self_fn() != 115) return 8;

  // Variadic macro with and without extra args
  if (SUM3(10) != 10) return 9;
  if (SUM3(10, 20) != 30) return 10;
  if (SUM3(10, 20, 30) != 60) return 11;

  // __COUNTER__ increments monotonically
  int c0 = __COUNTER__;
  int c1 = __COUNTER__;
  if (c1 != c0 + 1) return 12;

  // Adjacent string literal concatenation (Phase 6)
  const char *adj = "hello" " " "world";
  if (!str_eq(adj, "hello world")) return 13;

  // Trigraph ??= -> #, ??< -> {, ??> -> }
  int arr??(2??) = ??< 11, 22 ??>;
  if (arr[0] + arr[1] != 33) return 14;

  // Argument whitespace comes from the replacement list. A repeated
  // parameter expands once, even for a builtin with a side effect.
  if (!str_eq(XSTR(PAIR(  7)), "7+7")) return 15;
  int before = __COUNTER__;
  if ((PAIR(__COUNTER__)) != 2 * (before + 1)) return 16;
  if (__COUNTER__ != before + 2) return 17;

  // Comma pasting leaves the original argument tokens for rescan.
  // Adjacent tokens can have different disabled macros after substitution.
  if (!str_eq(XSTR(NEST(NEST(1, 2), 3)), "(0,NEST(1, 2), 3)")) return 18;
  if (!str_eq(XSTR(NEST(PASS_L(42), PAIR(3), 5)), "(0,PASS_L(42), 3+3, 5)")) return 19;
  if (!str_eq(XSTR(NEST(1, PASS_R(7))), "(0,1, PASS_R(7))")) return 20;

  return 0;
}
