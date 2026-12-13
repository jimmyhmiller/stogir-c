// expect-error: non-static initialization of a flexible array member
struct list { int count; int items[]; };
void f(void) {
    struct list a = { 2, {1, 2} };
}
