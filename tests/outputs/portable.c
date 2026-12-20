typedef unsigned long long word;
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

word mix_step(word a, word b) {
    _Bool selected = ((a ^ b) >> 9) & 6u;
    selected ^= a & 2;
    u8 lo = (u8)(a + 19);
    u16 hi = (u16)(b - 31u);
    u32 code = (u32)(a * 37u + b * 13u);
    if (selected) {
        hi += lo;
        selected = (a & b) >> 29;
    } else {
        lo += hi;
        selected = hi < lo;
    }
    return ((word)selected << 63) ^ ((word)code << 21) ^ ((word)hi << 8) ^ lo;
}

word run_steps(word a, word b, word n) {
    _Bool mode = a & 8;
    u32 hash = (u32)b;
    for (word i = 0; i < (n & 15); ++i) {
        word v = mix_step(a, b);
        a = (a << 13) ^ (a >> 51) ^ v;
        hash = (hash + (u32)(v >> 19)) * 2654435761u;
        if (mode) {
            b -= v * 7;
            mode = !(hash & 4u);
        } else {
            b += hash;
            mode = (a | b) & 16;
        }
    }
    return a + b + ((word)hash << 32) + mode;
}

word write_pair(u32 *restrict first, u16 *restrict second, word a, word b) {
    *first = (u32)(a >> 11);
    *second = (u16)(b >> 23);
    return ((word)*first << 16) | *second;
}
