typedef int ivec __attribute__((vector_size(16)));
typedef unsigned uvec __attribute__((vector_size(16)));

int main(void)
{
    char *p = malloc(20);
    if (!p || memset(p, 53, 20) != p || p[19] != 53) return 1;
    __UINTPTR_TYPE__ bits = p;
    char *alias = bits;
    if (alias != p) return 2;
    free(p);
    ivec v = { 5, -1, 3, 1 };
    uvec u = v;
    return u[0] != 5 || u[1] != ~0U || u[2] != 3 || u[3] != 1;
}
