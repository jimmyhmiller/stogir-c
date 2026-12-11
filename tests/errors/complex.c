// clang-accepts: optional C11 feature this compiler does not implement
// expect-error: _Complex types are not supported (__STDC_NO_COMPLEX__ is defined)
int main(void) { _Complex double z = 1.0; return (int)sizeof z; }
