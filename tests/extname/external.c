#ifndef __PRAGMA_REDEFINE_EXTNAME
#error missing redefine_extname feature macro
#endif

extern int data;
int *before(void) { return &data; }
#pragma redefine_extname data exported_data

#define APPLY_PRAGMA_(arg) _Pragma(#arg)
#define RENAME(a, b) APPLY_PRAGMA_(redefine_extname a b)
#define TARGET exported_apply
RENAME(apply, TARGET)
extern int apply(int);

#define BLOCK_LOCAL local_name
#pragma redefine_extname BLOCK_LOCAL exported_local

#pragma redefine_extname stable ignored
extern int stable(void) asm("exact");
extern int stable(void);

#pragma redefine_extname private ignored_private
static int private = 3;
extern int private;

#pragma redefine_extname entry exported_entry
int entry(int apply)
{
    extern int local_name;
    return apply + private + local_name;
}

int check(void)
{
    return before() == &data && data == 11 && apply(5) == 25 && stable() == 7;
}
