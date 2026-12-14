typedef int ivec __attribute__((vector_size(16)));
typedef unsigned uvec __attribute__((vector_size(16)));

struct fields {
    int values[3];
    union { int x; unsigned y; };
    unsigned bits : 4;
};

static struct fields a = { values: { [2] 11 }, y: 29, bits: 13 };

/* Cross the threshold for indexed lookup. Replacing a subarray must
   clear the implicit elements and preserve neighboring rows. */
#define PAIR(n) [0][n] = { n, n + 1 }, [1][n] = { n + 2, n + 3 }
static unsigned char rows[2][12][2] = {
    PAIR(0), PAIR(1), PAIR(2), PAIR(3), PAIR(4), PAIR(5),
    PAIR(6), PAIR(7), PAIR(8), PAIR(9), PAIR(10), PAIR(11),
    [0][4] = { 19 }, [1][2] = { 27 }, [0][8][0] = 18
};

int main(void)
{
    if (rows[0][4][0] != 19 || rows[0][4][1] != 0 || rows[0][5][0] != 5)
        return 3;
    if (rows[1][2][0] != 27 || rows[1][2][1] != 0 || rows[1][3][1] != 6)
        return 4;
    if (rows[0][8][0] != 18 || rows[0][8][1] != 9 || rows[1][11][1] != 14)
        return 5;
    struct fields b = { 5, 6, x: 7, bits: 3 };
    if (a.values[0] || a.values[2] != 11 || a.y != 29 || a.bits != 13)
        return 1;
    if (b.values[0] != 5 || b.values[1] != 6 || b.values[2] || b.x != 7 || b.bits != 3)
        return 2;
    ivec x = { 3, -1, 2, -2 }, y = { 3, 4, -2, -2 };
    uvec mask = x >= y;
    return mask[0] != ~0U || mask[1] || mask[2] != ~0U || mask[3] != ~0U;
}
