// Built with -fvisibility=hidden into a shared library, as CPython builds:
// only what a declaration marks default is exported.
#define API __attribute__((visibility("default")))

API int api_func(void);              // the prototype says default ...
int api_func(void) { return 1; }     // ... so the definition is exported

API int api_data = 2;
int internal_func(void) { return 3; }          // hidden by -fvisibility
int internal_data = 4;
__attribute__((visibility("hidden"))) int hidden_func(void) { return 5; }
int helper_proto(void) __attribute__((visibility("protected")));
int helper_proto(void) { return 6; }

#pragma GCC visibility push(default)
int pushed_func(void) { return 7; }            // default by the pragma
#define HIDE_START _Pragma("GCC visibility push(hidden)")
HIDE_START
int pushed_hidden(void) { return 8; }
_Pragma("GCC visibility pop")
#pragma GCC visibility pop
int after_pop(void) { return 9; }              // hidden by -fvisibility again

static int file_local(void) { return 10; }
int uses_all(void) { return internal_func() + hidden_func() + file_local() + internal_data; }
