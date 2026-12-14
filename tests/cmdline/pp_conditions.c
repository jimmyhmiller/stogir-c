/* The operand of defined stays raw even when the operator or the
   opening parenthesis comes from a macro expansion. */
#define EMPTY
#define TEST defined
#define CHECK defined(EMPTY
#if !TEST EMPTY || !TEST(EMPTY) || !CHECK)
#error defined expanded its operand
#endif
#if 0
#elifdef EMPTY
#define SELECTED 1
#elifndef !
#error skipped operand
#endif
#if 0
#elifndef ABSENT
#define OTHERWISE 1
#else
#define OTHERWISE 0
#endif
#if SELECTED != EXTENSIONS || OTHERWISE != EXTENSIONS
#error conditional directive mode
#endif
#if true != C23
#error wrong true keyword mode
#endif
#if !defined(__has_c_attribute) || !defined(__has_feature) || !defined(__has_extension)
#error feature probes must be visible to fallback guards
#endif
#define STD_ATTR maybe_unused
#define GNU_ATTR packed
#define PROBE __has_c_attribute
#define BUILTIN __builtin_memcpy
#if PROBE(STD_ATTR) != 202106L || __has_c_attribute(__nodiscard__) != 202003L
#error wrong standard attribute revision
#endif
#if !PROBE(gnu::GNU_ATTR) || !__has_attribute(GNU_ATTR) || !__has_builtin(BUILTIN)
#error feature query arguments must expand
#endif
#if PROBE(other::packed) || PROBE(gnu::not_an_attribute) || PROBE(packed)
#error attribute namespaces are distinct
#endif
#if !__has_extension(c_atomic) || !__has_feature(c_static_assert)
#error supported features must remain visible
#endif
#if u'\0' - 1 < 0 || U'\0' - 1 < 0
#error unsigned character constants in preprocessing expressions
#endif
#ifdef C23
#if u8'\0' - 1 < 0
#error unsigned UTF-8 character constant
#endif
#endif
#if 0 && (1 / 0)
#error short circuit
#elif !(1 || (1 % 0)) || (1 ? 0 : 1 / 0)
#error skipped operands
#elif (0 ? 1 / 0 : -1) >= 0 || (1 ? -1 : 0u) < 0
#error conditional conversions
#endif
#if (0, 1 << -2) || (1 ? 1, 0 : 1) || 3 >> -2 != 12 || (1u << 64) != 0
#error comma or shift count
#endif
#if 0xffffffffffffffff < 1 || 1 << -64 || -42 >> 64 != -1
#error shift limit or literal signedness
#endif

#define TAIL(...) , ##__VA_ARGS__
#ifdef GNU_MODE
#if !(1 TAIL())
#error missing argument
#endif
#define LEFT(x, ...) x ## , ## __VA_ARGS__
#if LEFT(13) != 13
#error placemarker from omitted variadic argument
#endif
#else
#if 2 TAIL() 0
#error empty argument
#endif
#endif

#if !#choice(first) || #choice(second) || !#choice
#error command line assertions
#endif
#assert choice(three EMPTY)
#unassert choice(first)
#if !#choice( three   EMPTY ) || #choice(first)
#error individual assertion
#endif
#unassert choice
#if #choice
#error all answers should be gone
#endif

/* The incomplete header name must be expanded before it can be used. */
#define LOCAL_HEADER pp_once.h>
#include <LOCAL_HEADER
#import "pp_once.h"
#include "pp_once.h"
#ifndef INCLUDED
#error header was not read
#endif

/* Keep the definition that began the call. Inside the argument use
   the definition in force when argument collection finished. */
#define SCORE(x) (3 * (x))
#define CAT(a, b) a ## b
#define JOIN(a, b) a ## ## b
static int JOIN(val, ue) = 21;
static int CAT(CAT,) (int x) { return x; }
int main(void) {
    int n = SCORE(9
#undef SCORE
#define SCORE - 2
                  SCORE);
    return n != value || (CAT)(n) != 21;
}

#line 4294967303
#if __LINE__ != 7
#error expected low 32 bits of line number
#endif
