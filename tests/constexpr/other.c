/* File-scope constexpr objects have internal linkage. */
constexpr int width = 19;
int other(void) { return *&width; }
