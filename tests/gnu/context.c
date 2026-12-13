// Exercise an actual transfer from a separate stack frame. The buffer can
// be copied and must restore the pre-alloca stack pointer on return.
static __attribute__((noinline)) void resume(void **saved, int depth) {
    if (depth) {
        resume(saved, depth - 1);
        return;
    }
    void *copy[5];
    __builtin_memcpy(copy, saved, sizeof(copy));
    __builtin_memset(saved, 0, sizeof(copy));
    __builtin_longjmp(copy, 1);
}

static int context(int n) {
    void *saved[5];
    volatile int seen = 0;
    volatile char *a = __builtin_alloca(n);
    a[0] = 12;
    a[n - 1] = 23;
    int r = __builtin_setjmp(saved);
    if (r == 0) {
        volatile char *b = __builtin_alloca(n + 31);
        b[n + 30] = 65;
        seen = b[n + 30];
        resume(saved, 7);
        return 0;
    }
    return r == 1 && seen == 65 && a[0] == 12 && a[n - 1] == 23;
}

static int leave(int x) {
    __label__ out, finish;
    int sum = 0;
    void first(int n) {
        void jump(void) {
            if (x) goto out;
            goto finish;
        }
        sum += n;
        if (!n) jump();
        else first(n - 1);
    }
    first(5);
    return -1;
out:
    return sum;
finish:
    return sum + 1;
}

static int label_value(int n) {
    __label__ one, two;
    void *choose(void) { return n == 1 ? &&one : &&two; }
    goto *choose();
one:
    return 11;
two:
    return 22;
}

int main(void) {
    if (!context(35) || !context(298)) return 1;
    if (leave(1) != 15 || leave(0) != 16) return 2;
    if (label_value(1) != 11 || label_value(2) != 22) return 3;
    return 0;
}
