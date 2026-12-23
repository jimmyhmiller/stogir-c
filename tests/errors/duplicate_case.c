// expect-error: duplicate_case.c:7: error: duplicate case value
// expect-error: duplicate_case.c:14: error: duplicate case value
int f(unsigned v)
{
    switch (v) {
        case 0xffffffff: return 1;
        case -1: return 2; // the same unsigned number
    }
    return 0;
}
int g(int v)
{
    switch (v) { case 7: return 1; case 100: return 2;
        case 5 ... 9: return 3; }
    return 0;
}
