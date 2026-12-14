/* Computed gotos, each way the compiler lowers them: through a constant table
 * of the function's labels (a switch on the index), through other values (one
 * shared switch on the label), and inside a variable length array's scope
 * (a switch at the goto, giving the array's storage back on the way out). */
#include <stdio.h>
#include <string.h>

/* A threaded interpreter over a constant table, as QuickJS and Lua dispatch. */
static long run_const(const unsigned char *pc, long acc) {
  static const void *const ops[] = { &&op_add, &&op_mul, &&op_sub, &&op_xor, &&op_shl, &&op_shr, &&op_neg, &&op_halt };
  goto *ops[*pc++];
op_add: acc += *pc++; goto *ops[*pc++];
op_mul: acc *= *pc++; goto *ops[*pc++];
op_sub: acc -= *pc++; goto *ops[*pc++];
op_xor: acc ^= *pc++; goto *ops[*pc++];
op_shl: acc <<= (*pc++ & 15); goto *ops[*pc++];
op_shr: acc >>= (*pc++ & 15); goto *ops[*pc++];
op_neg: acc = -acc; goto *ops[*pc++];
op_halt: return acc;
}

/* A table with holes (null entries the program never reaches), indexed by a
 * signed value, and two tables in one function. */
static int run_two(const signed char *code, int n) {
  static const void *const first[8] = { [1] = &&a1, [3] = &&a3, [5] = &&a5, [7] = &&done };
  static const void *const second[] = { &&b0, &&b1 };
  int total = 0, i = 0;
  goto *first[code[i++]];
a1: total += 1; goto *second[total & 1];
a3: total += 3; goto *second[total & 1];
a5: total += 5; goto *second[total & 1];
b0: total *= 2; if (i >= n) goto done; goto *first[code[i++]];
b1: total += 7; if (i >= n) goto done; goto *first[code[i++]];
done: return total;
}

/* A table the program writes, and a label held in a plain variable: not a
 * constant table, so these go by the shared switch on the label. */
static int run_mutable(int rounds) {
  static void *table[3] = { &&x0, &&x1, &&x2 };
  void *next = &&x0;
  int acc = 0;
  if (rounds < 0) { table[0] = &&x2; }
  goto *next;
x0: acc += 2; next = table[1]; if (--rounds <= 0) goto out; goto *next;
x1: acc *= 3; next = (acc & 1) ? table[2] : table[0]; if (--rounds <= 0) goto out; goto *next;
x2: acc -= 1; next = table[0]; if (--rounds <= 0) goto out; goto *next;
out: return acc;
}

/* A computed goto out of a variable length array's scope. */
static int run_vla(int n) {
  static const void *const after[] = { &&small, &&large };
  int sum = 0;
  for (int round = 0; round < 3; round++) {
    {
      int v[n + round];
      for (int k = 0; k < n + round; k++) v[k] = k * (round + 1);
      for (int k = 0; k < n + round; k++) sum += v[k];
      goto *after[sum > 40];
    }
  small: sum += 1; continue;
  large: sum += 100;
  }
  return sum;
}

int main(void) {
  unsigned char prog[] = { 0, 5, 1, 7, 2, 3, 3, 0x55, 4, 3, 5, 1, 6, 0, 100, 7 };
  printf("const: %ld\n", run_const(prog, 1));
  long total = 0;
  for (int r = 0; r < 1000; r++) {
    prog[1] = (unsigned char)(r & 31);
    total += run_const(prog, r);
  }
  printf("const loop: %ld\n", total);
  signed char code[] = { 1, 3, 5, 3, 1, 5, 5, 3 };
  printf("two: %d %d %d\n", run_two(code, 8), run_two(code, 3), run_two((const signed char *)"\7", 1));
  printf("mutable: %d %d %d\n", run_mutable(1), run_mutable(7), run_mutable(20));
  printf("vla: %d %d\n", run_vla(2), run_vla(9));
  return 0;
}
