// expect-error: multiple default labels in one switch
int f(int key) {
    switch (key) {
    default: return 1;
    default: return 2;
    }
}
