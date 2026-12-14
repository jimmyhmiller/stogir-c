/* Compile one copy as a shared library, then let an executable replace
   the public definitions and optionally provide the weak references. */
typedef int (*function)(void);

#ifdef DRIVER
int exported_data = 51;
int exported_func(void) { return 52; }
int *localp(void);
function localf(void);
int *publicp(void);
function publicf(void);
int *weakp(void);
function weakf(void);
#ifdef PROVIDE
int optional_data = 61;
int optional_func(void) { return 62; }
#endif

int main(void) {
    if (*localp() != 31 || localf()() != 31) return 1;
    *localp() += 1;
    if (localf()() != 32) return 2;
    if (publicp() != &exported_data || publicf() != exported_func) return 3;
#ifdef PROVIDE
    if (weakp() != &optional_data || weakf() != optional_func) return 4;
#else
    if (weakp() || weakf()) return 5;
#endif
    return 0;
}
#else
static int local_data = 31;
static int local_func(void) { return local_data; }
int exported_data = 41;
int exported_func(void) { return 42; }
extern int optional_data __attribute__((weak));
extern int optional_func(void) __attribute__((weak));
int *localp(void) { return &local_data; }
function localf(void) { return local_func; }
int *publicp(void) { return &exported_data; }
function publicf(void) { return exported_func; }
int *weakp(void) { return &optional_data; }
function weakf(void) { return optional_func; }
#endif
