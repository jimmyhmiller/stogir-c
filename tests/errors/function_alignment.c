// expect-error: function_alignment.c:6: error: alignment is not a power of two
// expect-error: function_alignment.c:7: error: alignment is not a power of two
// expect-error: function_alignment.c:8: error: alignment is not a power of two
// expect-error: function_alignment.c:9: error: alignment is more than 4294967296 bytes
// expect-error: function_alignment.c:10: error: alignment is not an integer constant expression
void none(void) __attribute__((aligned(0)));
void negative(void) __attribute__((aligned(-16)));
int three __attribute__((aligned(3)));
void most(void) __attribute__((aligned(1ll << 33)));
void half(void) __attribute__((aligned(0.5)));
