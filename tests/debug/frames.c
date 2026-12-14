/* Exercise recursive typedefs, bit fields and a prologue with stack probes. */
typedef enum { FIRST = 1, NEG = -1 } Kind;
typedef struct Node Node;
struct Node {
    unsigned flags : 6;
    int bits : 7;
    Kind kind;
    Node *next;
};

int total = 5;

__attribute__((noinline)) int visit(Node *node, int x) {
    int y = x * 2;
    return y + node->bits + total; /* inspect */
}

__attribute__((noinline)) int outer(Node *node, int value) {
    volatile char space[32768];
    space[0] = 9;
    space[sizeof space - 1] = 3;
    /* GDB must see the reassigned parameter in this frame during visit. */
    if (node->kind == NEG)
        value += total;
    int result = visit(node, value);
    return result + space[0] - space[sizeof space - 1];
}

int main(void) {
    Node n = {30, -20, NEG, 0};
    return outer(&n, -1) + 1;
}
