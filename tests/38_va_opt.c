#include <stdio.h>

#define NOTHING
#define EXPANDED 12
#define ARRAY(...) (int[]){ 7 __VA_OPT__(,) __VA_ARGS__ }
#define REST(first, ...) __VA_OPT__(,) __VA_ARGS__
#define VALUES(...) ((int[]){9 REST(__VA_ARGS__)})
#define STRING(...) #__VA_OPT__(__VA_ARGS__)
#define PRODUCT(x, ...) (x __VA_OPT__(* (1 + (__VA_ARGS__))))
#define PASTE(a, ...) a ## __VA_OPT__(__VA_ARGS__) ## tail
#define LEFT(...) 3 + __VA_OPT__(__VA_ARGS__) ## tail
#define INSIDE(a, ...) #__VA_OPT__(a ## __VA_ARGS__)
#define TWICE(...) __VA_OPT__(__VA_ARGS__ + __VA_ARGS__)

int main(void) {
    int ptail = 4, p12tail = 5, tail = 9;
    printf("%zu %zu %zu %d %d\n", sizeof ARRAY(), sizeof ARRAY(NOTHING),
           sizeof ARRAY(3, 4), VALUES(3)[0], VALUES(1, 2, 3)[2]);
    printf("'%s' '%s' '%s' '%s'\n", STRING(), STRING(NOTHING),
           STRING(EXPANDED), INSIDE(pre, EXPANDED));
    printf("%d %d %d %d %d %d\n", PRODUCT(8), PRODUCT(5, (1 + 2)),
           PASTE(p), PASTE(p, NOTHING), PASTE(p, EXPANDED), LEFT());
    int a = TWICE(__COUNTER__);
    printf("%d %d\n", a, __COUNTER__);
}
