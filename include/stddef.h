/* libc headers request individual names without importing the whole header.
   Leave the full include guard open until a normal inclusion. */
#if !defined(__need_size_t) && !defined(__need_ptrdiff_t) && \
    !defined(__need_wchar_t) && !defined(__need_wint_t) && !defined(__need_NULL)
#ifndef _STOGIR_STDDEF_H
#define _STOGIR_STDDEF_H
#define __need_size_t
#define __need_ptrdiff_t
#define __need_wchar_t
#define __need_NULL

typedef struct {
  long long __ll;
  long double __ld;
} max_align_t;

#if __STDC_VERSION__ > 201710L
#define unreachable() __builtin_unreachable()
#endif
#define offsetof(type, member) __builtin_offsetof(type, member)
#endif
#endif

#ifdef __need_ptrdiff_t
#undef __need_ptrdiff_t
#ifndef _STOGIR_PTRDIFF_T
#define _STOGIR_PTRDIFF_T
typedef __PTRDIFF_TYPE__ ptrdiff_t;
#endif
#endif

#ifdef __need_size_t
#undef __need_size_t
#ifndef _STOGIR_SIZE_T
#define _STOGIR_SIZE_T
typedef __SIZE_TYPE__ size_t;
#endif
#endif

#ifdef __need_wchar_t
#undef __need_wchar_t
#ifndef _STOGIR_WCHAR_T
#define _STOGIR_WCHAR_T
typedef __WCHAR_TYPE__ wchar_t;
#endif
#endif

#ifdef __need_wint_t
#undef __need_wint_t
#ifndef _STOGIR_WINT_T
#define _STOGIR_WINT_T
typedef __WINT_TYPE__ wint_t;
#endif
#endif

#ifdef __need_NULL
#undef __need_NULL
#undef NULL
#define NULL ((void *)0)
#endif
