// expect-error: case_not_constant.c:5: error: case label is not an integer constant expression
int f(int v, int n)
{
    switch (v) {
        case n: return 1;
        default: return 0;
    }
}
