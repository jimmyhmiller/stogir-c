// An explicit trap in a default arm is observable, even in a dense
// switch. Do not use the final case as a fallback for invalid input.
#include <signal.h>
#include <stdlib.h>

static void trapped(int sig)
{
    _Exit(sig == SIGILL ? 0 : 1);
}

__attribute__((noinline)) int run(unsigned op)
{
    switch (op) {
    case 0: return 19;
    case 1: return 28;
    case 2: return 37;
    case 3: return 46;
    case 4: return 65;
    case 5: return 87;
    default: __builtin_trap();
    }
}

int main(void)
{
    if (run(2) != 37 || run(5) != 87) return 1;
    if (signal(SIGILL, trapped) == SIG_ERR) return 2;
    volatile unsigned index = 7;
    return run(index);
}
