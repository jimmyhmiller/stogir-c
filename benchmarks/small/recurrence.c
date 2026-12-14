#include <stddef.h>
#include <stdint.h>

uint64_t run(const uint32_t *data, size_t n, uint64_t acc, uint64_t carry);

#ifndef DRIVER
uint64_t run(const uint32_t *data, size_t n, uint64_t acc, uint64_t carry) {
    for (size_t i = 0; i < n; ++i) {
#ifdef PAIR
        uint64_t next = (carry + data[i]) + acc;
#else
        uint64_t next = (carry + acc) + data[i];
#endif
        carry = acc;
        acc = next;
    }
    return acc ^ carry;
}
#else
#include <stdio.h>

int main(void) {
    uint32_t data[1024];
    for (uint32_t i = 0; i < 1024; ++i)
        data[i] = (i * 2654435761u) ^ (i >> 3);
    uint64_t hash = 1;
    for (uint32_t k = 0; k < 32768; ++k)
        hash = run(data, 1024 - (k & 15), hash, ~hash);
    printf("%llu\n", (unsigned long long)hash);
}
#endif
