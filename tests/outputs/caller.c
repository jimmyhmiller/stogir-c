#include <stdio.h>

/* The producer and both runners exchange full words. Read back the memory
   independently so an optimized return value cannot hide a dropped store. */
typedef unsigned long long word;
extern word run_steps(word a, word b, word n);
extern word write_pair(unsigned int *first, unsigned short *second, word a, word b);

int main(void) {
    word input[3];
    while (fread(input, sizeof(input), 1, stdin) == 1) {
        unsigned int first = 0;
        unsigned short second = 0;
        word value = run_steps(input[0], input[1], input[2]);
        word pair = write_pair(&first, &second, input[0], input[1]);
        word result[4] = {value, pair, first, second};
        if (fwrite(result, sizeof(result), 1, stdout) != 1)
            return 1;
    }
    return ferror(stdin) || fflush(stdout) != 0;
}
