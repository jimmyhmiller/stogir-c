// Test 06: Real macOS/POSIX SDK headers (<stdio.h>, <stdlib.h>, <string.h>, <ctype.h>, <math.h>, <setjmp.h>)
// + real C program (qsort, snprintf, malloc/free, setjmp/longjmp, printf output diff vs clang!)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <setjmp.h>

static int cmp_int(const void *a, const void *b) {
  int x = *(const int *)a;
  int y = *(const int *)b;
  return (x > y) - (x < y);
}

static jmp_buf g_jb;

static void jump_deep(int code) {
  longjmp(g_jb, code);
}

int main(void) {
  // qsort + malloc/free
  int *arr = (int *)malloc(8 * sizeof(int));
  int init[8] = { 42, -5, 17, 0, 99, 3, -5, 11 };
  memcpy(arr, init, sizeof(init));
  qsort(arr, 8, sizeof(int), cmp_int);
  for (int i = 0; i < 8; i++) {
    printf("%d%s", arr[i], i == 7 ? "\n" : " ");
  }
  free(arr);

  // snprintf + string/ctype functions
  char buf[64];
  snprintf(buf, sizeof(buf), "val=%d pi=%.2f str=%s", 123, 3.14159, "ok");
  printf("%s len=%zu\n", buf, strlen(buf));
  for (size_t i = 0; buf[i]; i++) buf[i] = (char)toupper((unsigned char)buf[i]);
  printf("%s\n", buf);

  // math.h
  double s = sqrt(2.0);
  printf("sqrt2=%.4f\n", s);

  // setjmp / longjmp
  volatile int state = 1;
  int r = setjmp(g_jb);
  if (r == 0) {
    state = 2;
    jump_deep(77);
  }
  printf("jmp=%d state=%d\n", r, state);
  return 0;
}
