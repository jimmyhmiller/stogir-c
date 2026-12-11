// Assembled by the system's assembler through stogir-cc, preprocessed first
// with the -D test.py gives (ANSWER).
#if defined(__APPLE__)
#define SYM(x) _##x
#else
#define SYM(x) x
#endif
	.text
	.globl SYM(asm_answer)
SYM(asm_answer):
#if defined(__x86_64__)
	movl $ANSWER, %eax
	ret
#elif defined(__aarch64__)
	mov w0, #ANSWER
	ret
#else
#error "no assembly for this machine"
#endif
#if defined(__linux__)
	.section .note.GNU-stack,"",@progbits
#endif
