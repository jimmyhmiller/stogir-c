// expect-error: fallthrough outside a switch
// expect-error: attribute 'fallthrough' takes no arguments
void f(int n) {
    [[fallthrough]];
    switch (n) {
    case 1: [[fallthrough()]];
    default: break;
    }
}
