// expect-error: non-static initialization of a flexible array member
struct list { int count; int items[]; };
int f(void) {
    struct list *a = &(struct list){ 2, {1, 2} };
    return a->items[0];
}
