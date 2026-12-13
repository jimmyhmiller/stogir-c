struct entry { int a, b[3], c; };
struct row { struct entry cells[3]; int d; };
static struct row rows[5] = { [1 ... 4].cells[0 ... 1].b[0 ... 1] = 4, 5, 6, 7 };
static struct entry reset[2] = {
    {1, {2, 3, 4}, 5}, {6, {7, 8, 9}, 10},
    [0] = { .b[2] = 11 }, [1].b = {12},
};
static char strings[2][6] = { "abcde", "defgh", [1] = "y" };
static volatile int calls;

int main(void) {
    if (reset[0].a || reset[0].b[0] || reset[0].b[1] || reset[0].b[2] != 11 || reset[0].c) return 1;
    if (reset[1].a != 6 || reset[1].b[0] != 12 || reset[1].b[1] || reset[1].b[2] || reset[1].c != 10) return 2;
    if (strings[0][2] != 'c' || strings[1][0] != 'y' || strings[1][2]) return 3;
    for (int i = 1; i < 5; ++i) {
        for (int j = 0; j < 2; ++j) {
            int last = i == 4 && j == 1;
            struct entry *p = &rows[i].cells[j];
            if (p->a || p->b[0] != 4 || p->b[1] != 4) return 4;
            if (p->b[2] != last * 5 || p->c != last * 6) return 5;
        }
        if (rows[i].cells[2].a != (i == 4 ? 7 : 0)) return 6;
    }
    int a[10] = { [1 ... 9] = ++calls, [1] = 21, [5] = 22 };
    if (calls != 1 || a[1] != 21 || a[2] != 1 || a[5] != 22 || a[9] != 1) return 7;
    int b[3][4] = { [0 ... 2][1 ... 2] = ++calls, 19 };
    if (calls != 2 || b[0][1] != 2 || b[1][2] != 2 || b[0][3] || b[2][3] != 19) return 8;
    struct entry c[6] = { [0 ... 5] = { 1, { 2, 3, 4 }, 5 }, [1 ... 4] = { .c = 7 } };
    if (c[0].b[1] != 3 || c[2].b[1] || c[3].c != 7 || c[5].a != 1) return 9;
    return 0;
}
