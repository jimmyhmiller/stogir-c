// expect-error: case_not_constant.c:8: error: case label is not an integer constant expression
// expect-error: case_not_constant.c:9: error: case label is not an integer constant expression
// expect-error: case_not_constant.c:10: error: case label is not an integer constant expression
// expect-error: case_not_constant.c:11: error: case label is not an integer constant expression
int f(int v, int n)
{
    switch (v) {
        case n: return 1;
        case 1 / 0: return 2;
        case 8 % (n - n): return 3;
        case 4 + 7 % 0: return 4;
        case 1 ? 6 : 1 / 0: return 5; // this one is
        default: return 0;
    }
}
