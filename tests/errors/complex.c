// expect-error: invalid operator '<' on complex operands
int compare(double _Complex z) { return z < 1.0; }
