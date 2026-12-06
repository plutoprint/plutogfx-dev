#ifndef PLUTOGFX_REF_COUNT_H
#define PLUTOGFX_REF_COUNT_H

#if defined(_WIN32)

#include <windows.h>

typedef LONG plutogfx_ref_count_t;

#define plutogfx_init_reference(ob) ((ob)->ref_count = 1)
#define plutogfx_increment_reference(ob) (void)(ob && InterlockedIncrement(&(ob)->ref_count))
#define plutogfx_destroy_reference(ob) (ob && InterlockedDecrement(&(ob)->ref_count) == 0)
#define plutogfx_get_reference_count(ob) ((ob) ? InterlockedCompareExchange((LONG*)&(ob)->ref_count, 0, 0) : 0)

#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && !defined(__STDC_NO_ATOMICS__)

#include <stdatomic.h>

typedef atomic_int plutogfx_ref_count_t;

#define plutogfx_init_reference(ob) atomic_init(&(ob)->ref_count, 1)
#define plutogfx_increment_reference(ob) (void)(ob && atomic_fetch_add(&(ob)->ref_count, 1))
#define plutogfx_destroy_reference(ob) (ob && atomic_fetch_sub(&(ob)->ref_count, 1) == 1)
#define plutogfx_get_reference_count(ob) ((ob) ? atomic_load(&(ob)->ref_count) : 0)

#else

typedef int plutogfx_ref_count_t;

#define plutogfx_init_reference(ob) ((ob)->ref_count = 1)
#define plutogfx_increment_reference(ob) (void)(ob && ++(ob)->ref_count)
#define plutogfx_destroy_reference(ob) (ob && --(ob)->ref_count == 0)
#define plutogfx_get_reference_count(ob) ((ob) ? (ob)->ref_count : 0)

#endif

#endif // PLUTOGFX_REF_COUNT_H
