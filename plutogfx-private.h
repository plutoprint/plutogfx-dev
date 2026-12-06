#ifndef PLUTOGFX_PRIVATE_H
#define PLUTOGFX_PRIVATE_H

#include "plutogfx.h"
#include "plutogfx-array.h"

#if defined(_MSC_VER)
#define PLUTOGFX_THREAD_LOCAL __declspec(thread)
#else
#define PLUTOGFX_THREAD_LOCAL __thread
#endif

typedef int plutogfx_ref_count_t;

#define plutogfx_init_reference(ob) ((ob)->ref_count = 1)
#define plutogfx_increment_reference(ob) (void)(ob && ++(ob)->ref_count)
#define plutogfx_destroy_reference(ob) (ob && --(ob)->ref_count == 0)
#define plutogfx_get_reference_count(ob) ((ob) ? (ob)->ref_count : 0)

#endif /* PLUTOGFX_PRIVATE_H */
