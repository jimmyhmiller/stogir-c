typedef int ivec __attribute__((vector_size(16)));
typedef unsigned uvec __attribute__((vector_size(16)));

struct fields {
    int values[3];
    union { int x; unsigned y; };
    unsigned bits : 4;
};

static struct fields a = { values: { [2] 11 }, y: 29, bits: 13 };

int main(void)
{
    struct fields b = { 5, 6, x: 7, bits: 3 };
    if (a.values[0] || a.values[2] != 11 || a.y != 29 || a.bits != 13)
        return 1;
    if (b.values[0] != 5 || b.values[1] != 6 || b.values[2] || b.x != 7 || b.bits != 3)
        return 2;
    ivec x = { 3, -1, 2, -2 }, y = { 3, 4, -2, -2 };
    uvec mask = x >= y;
    return mask[0] != ~0U || mask[1] || mask[2] != ~0U || mask[3] != ~0U;
}
