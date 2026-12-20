// What is read before a branch that only one side wants: not past a write, a call, or the end
// of the object it is in.
#include <stdio.h>
struct node {
    int kind;
    struct node *left, *right;
    long value;
};
int calls;
__attribute__((noinline)) int touch(struct node *n) {
    calls++;
    n->value += 5;
    return n->kind;
}
__attribute__((noinline)) int take(struct node n) { return n.kind + (n.left ? 2 : 0); }
__attribute__((noinline)) long stored(struct node *n, long *p, int c) {
    long v = n->value;
    *p = 7;
    if (c) return v;
    return *p;
}
__attribute__((noinline)) long called(struct node *n, int c) {
    long v = n->value;
    int k = touch(n);
    if (c > k) return v;
    return k;
}
__attribute__((noinline)) long wanted(struct node *n, int c) {
    long v = n->value;
    struct node *l = n->left;
    if (c) {
        if (l) return l->value + v;
        return v;
    }
    return n->kind;
}
static int constant(struct node *n, long *v) {
    struct node a = *n, b;
    if (a.right) {
        b = *a.right;
        if (!constant(&b, v)) return 0;
    }
    long t = a.value;
    if (a.kind == 3) return 0;
    if (a.kind == 1) {
        *v += t;
        return 1;
    }
    return a.left ? constant(a.left, v) : take(a);
}
__attribute__((noinline)) int swapped(int *h, int i, int n) {
    int t = h[i], u = h[i + 1];
    if (i >= n) return -1;
    h[i + 1] = t;
    if (u > t) {
        h[i] = u;
        return u;
    }
    return t;
}
int main(void) {
    struct node c = {1, 0, 0, 40}, b = {2, &c, 0, 30}, a = {2, &b, &c, 20}, d = {3, 0, &a, 10};
    long v = 0;
    printf("%ld %ld ", stored(&a, &a.value, 1), stored(&a, &a.value, 0));
    printf("%ld %ld %ld ", called(&b, 5), called(&b, 0), b.value);
    printf("%ld %ld %ld ", wanted(&a, 1), wanted(&a, 0), wanted(&c, 1));
    printf("%d ", constant(&a, &v));
    printf("%ld %d ", v, constant(&d, &v));
    printf("%ld %d\n", v, calls);
    int h[6] = {4, 9, 2, 7, 1, 8};
    printf("%d ", swapped(h, 0, 5));
    printf("%d ", swapped(h, 2, 5));
    printf("%d ", swapped(h, 4, 4));
    for (int i = 0; i < 6; i++) printf("%d ", h[i]);
    printf("\n");
}
