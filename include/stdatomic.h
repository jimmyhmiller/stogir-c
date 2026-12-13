#ifndef _STOGIR_STDATOMIC_H
#define _STOGIR_STDATOMIC_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
  memory_order_relaxed = 0,
  memory_order_consume = 1,
  memory_order_acquire = 2,
  memory_order_release = 3,
  memory_order_acq_rel = 4,
  memory_order_seq_cst = 5
} memory_order;

// Every one of these types is accessed in one instruction (C11 §7.17.1p3).
#define ATOMIC_BOOL_LOCK_FREE 2
#define ATOMIC_CHAR_LOCK_FREE 2
#define ATOMIC_CHAR16_T_LOCK_FREE 2
#define ATOMIC_CHAR32_T_LOCK_FREE 2
#define ATOMIC_WCHAR_T_LOCK_FREE 2
#define ATOMIC_SHORT_LOCK_FREE 2
#define ATOMIC_INT_LOCK_FREE 2
#define ATOMIC_LONG_LOCK_FREE 2
#define ATOMIC_LLONG_LOCK_FREE 2
#define ATOMIC_POINTER_LOCK_FREE 2

#define kill_dependency(y) (y)

#define ATOMIC_VAR_INIT(value) (value)
#define atomic_init(obj, value) ((void)(*(obj) = (value)))
#define ATOMIC_FLAG_INIT { 0 }

typedef _Atomic _Bool atomic_bool;
typedef _Atomic char atomic_char;
typedef _Atomic signed char atomic_schar;
typedef _Atomic unsigned char atomic_uchar;
typedef _Atomic short atomic_short;
typedef _Atomic unsigned short atomic_ushort;
typedef _Atomic int atomic_int;
typedef _Atomic unsigned int atomic_uint;
typedef _Atomic long atomic_long;
typedef _Atomic unsigned long atomic_ulong;
typedef _Atomic long long atomic_llong;
typedef _Atomic unsigned long long atomic_ullong;
typedef _Atomic size_t atomic_size_t;
typedef _Atomic ptrdiff_t atomic_ptrdiff_t;
typedef _Atomic intptr_t atomic_intptr_t;
typedef _Atomic uintptr_t atomic_uintptr_t;
typedef _Atomic intmax_t atomic_intmax_t;
typedef _Atomic uintmax_t atomic_uintmax_t;
#ifdef __CHAR8_TYPE__
#define ATOMIC_CHAR8_T_LOCK_FREE ATOMIC_CHAR_LOCK_FREE
typedef _Atomic __CHAR8_TYPE__ atomic_char8_t;
#endif
typedef _Atomic uint_least16_t atomic_char16_t;
typedef _Atomic uint_least32_t atomic_char32_t;
typedef _Atomic __WCHAR_TYPE__ atomic_wchar_t;
typedef _Atomic int_least8_t atomic_int_least8_t;
typedef _Atomic uint_least8_t atomic_uint_least8_t;
typedef _Atomic int_least16_t atomic_int_least16_t;
typedef _Atomic uint_least16_t atomic_uint_least16_t;
typedef _Atomic int_least32_t atomic_int_least32_t;
typedef _Atomic uint_least32_t atomic_uint_least32_t;
typedef _Atomic int_least64_t atomic_int_least64_t;
typedef _Atomic uint_least64_t atomic_uint_least64_t;
typedef _Atomic int_fast8_t atomic_int_fast8_t;
typedef _Atomic uint_fast8_t atomic_uint_fast8_t;
typedef _Atomic int_fast16_t atomic_int_fast16_t;
typedef _Atomic uint_fast16_t atomic_uint_fast16_t;
typedef _Atomic int_fast32_t atomic_int_fast32_t;
typedef _Atomic uint_fast32_t atomic_uint_fast32_t;
typedef _Atomic int_fast64_t atomic_int_fast64_t;
typedef _Atomic uint_fast64_t atomic_uint_fast64_t;

typedef struct { _Atomic unsigned char _val; } atomic_flag;

static inline void atomic_thread_fence(memory_order order) {
  __c11_atomic_thread_fence(order);
}
static inline void atomic_signal_fence(memory_order order) {
  __c11_atomic_signal_fence(order);
}
#define atomic_thread_fence(order) __c11_atomic_thread_fence(order)
#define atomic_signal_fence(order) __c11_atomic_signal_fence(order)
#define atomic_is_lock_free(obj) __atomic_is_lock_free(sizeof(*(obj)), (obj))

#define atomic_store_explicit(obj, val, order) __c11_atomic_store(obj, val, order)
#define atomic_store(obj, val) __c11_atomic_store(obj, val, memory_order_seq_cst)
#define atomic_load_explicit(obj, order) __c11_atomic_load(obj, order)
#define atomic_load(obj) __c11_atomic_load(obj, memory_order_seq_cst)
#define atomic_exchange_explicit(obj, val, order) __c11_atomic_exchange(obj, val, order)
#define atomic_exchange(obj, val) __c11_atomic_exchange(obj, val, memory_order_seq_cst)
#define atomic_compare_exchange_strong_explicit(obj, exp, des, succ, fail) __c11_atomic_compare_exchange_strong(obj, exp, des, succ, fail)
#define atomic_compare_exchange_strong(obj, exp, des) __c11_atomic_compare_exchange_strong(obj, exp, des, memory_order_seq_cst, memory_order_seq_cst)
#define atomic_compare_exchange_weak_explicit(obj, exp, des, succ, fail) __c11_atomic_compare_exchange_weak(obj, exp, des, succ, fail)
#define atomic_compare_exchange_weak(obj, exp, des) __c11_atomic_compare_exchange_weak(obj, exp, des, memory_order_seq_cst, memory_order_seq_cst)
#define atomic_fetch_add_explicit(obj, val, order) __c11_atomic_fetch_add(obj, val, order)
#define atomic_fetch_add(obj, val) __c11_atomic_fetch_add(obj, val, memory_order_seq_cst)
#define atomic_fetch_sub_explicit(obj, val, order) __c11_atomic_fetch_sub(obj, val, order)
#define atomic_fetch_sub(obj, val) __c11_atomic_fetch_sub(obj, val, memory_order_seq_cst)
#define atomic_fetch_or_explicit(obj, val, order) __c11_atomic_fetch_or(obj, val, order)
#define atomic_fetch_or(obj, val) __c11_atomic_fetch_or(obj, val, memory_order_seq_cst)
#define atomic_fetch_xor_explicit(obj, val, order) __c11_atomic_fetch_xor(obj, val, order)
#define atomic_fetch_xor(obj, val) __c11_atomic_fetch_xor(obj, val, memory_order_seq_cst)
#define atomic_fetch_and_explicit(obj, val, order) __c11_atomic_fetch_and(obj, val, order)
#define atomic_fetch_and(obj, val) __c11_atomic_fetch_and(obj, val, memory_order_seq_cst)

static inline _Bool atomic_flag_test_and_set_explicit(volatile atomic_flag *obj, memory_order order) {
  return __c11_atomic_exchange(&obj->_val, 1, order) != 0;
}
static inline _Bool atomic_flag_test_and_set(volatile atomic_flag *obj) {
  return atomic_flag_test_and_set_explicit(obj, memory_order_seq_cst);
}
static inline void atomic_flag_clear_explicit(volatile atomic_flag *obj, memory_order order) {
  __c11_atomic_store(&obj->_val, 0, order);
}
static inline void atomic_flag_clear(volatile atomic_flag *obj) {
  atomic_flag_clear_explicit(obj, memory_order_seq_cst);
}

#endif
