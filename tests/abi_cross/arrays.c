#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* A separate translation unit observes the physical address. The compiler
 * defining the object cannot fold the test using its own expectations. */
int misplaced(const void *, unsigned);
int check_arrays(size_t);
extern const char header[16];
extern unsigned words[4];

struct fields { char tag, bytes[16], end; };
_Static_assert(sizeof(struct fields) == 18, "field layout");
_Static_assert(offsetof(struct fields, bytes) == 1, "no padding before member");
_Static_assert(_Alignof(char[16]) == 1, "C array type alignment");
_Static_assert(__alignof__(header) == 1, "GNU identifier alignment");

#ifdef PROVIDER
const char lead[] = "ab";
const char header[] = "packed-data-123";
unsigned words[4];
#ifndef DIRECT
_Thread_local char thread_array[17];
__attribute__((section(".one"), aligned(1))) unsigned char packed_array[31];
#endif
_Alignas(32) unsigned char strong[16];
_Alignas(2) unsigned char weak_array[16];
_Static_assert(__alignof__(weak_array) == 2, "explicit alignment");
_Static_assert(__alignof__(strong) == 32, "over-alignment");

int check_arrays(size_t n) {
    static char tiny[3], large[17];
    char small[3], local[17], inferred[] = "packed-data-123", vla[n];
    _Static_assert(__alignof__(local) == 1, "local array type alignment");
    if (misplaced(lead, 1) || misplaced(tiny, 1) || misplaced(small, 1)) return 1;
    if (misplaced(header, 16) || misplaced(large, 16) || misplaced(words, 16)) return 2;
    if (misplaced(local, 16) || misplaced(inferred, 16) || misplaced(vla, 16)) return 3;
    if (misplaced(strong, 32)) return 4;
#ifndef DIRECT
    if (misplaced(thread_array, 16)) return 5;
#endif
    return 0;
}
#else
int misplaced(const void *p, unsigned n) {
    return ((uintptr_t)p & (n - 1)) != 0;
}

void copy_header(void *destination) {
    memcpy(destination, header, 16);
}

int main(void) {
    char dest[16];
    int r = check_arrays(5);
    if (r) return r;
    copy_header(dest);
    return memcmp(dest, "packed-data-123", 16) != 0;
}
#endif
