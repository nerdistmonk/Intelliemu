/*
 * Force-included into every jzutils file (see CMakeLists.txt).  A failed
 * memory request ends the tool with a message, so no caller sees NULL.
 */
#ifndef JZ_OOM_H_
#define JZ_OOM_H_

/* The C++ headers #undef malloc and friends, so pull them in first. */
#ifdef __cplusplus
# include <cstdlib>
# include <cstring>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline void *oom_check(void *p)
{
    if (!p)
    {
        fputs("out of memory\n", stderr);
        exit(1);
    }
    return p;
}

/* Macros, so leak reports still point at the line that made the request.
   realloc(ptr, 0) frees ptr and may return NULL: not a failure. */
#undef strdup
#define malloc(size)        oom_check(malloc(size))
#define calloc(count, size) oom_check(calloc((count), (size)))
#define strdup(s)           ((char *)oom_check(strdup(s)))
#define realloc(ptr, size) __extension__ ({                 \
    const size_t oom_size_ = (size);                        \
    void *const oom_new_ = realloc((ptr), oom_size_);       \
    oom_size_ ? oom_check(oom_new_) : oom_new_; })

#endif
