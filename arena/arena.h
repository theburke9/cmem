#ifndef CMEM_ARENA_H
#define CMEM_ARENA_H

#include <stdalign.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ARENA_DEFAULT_ALIGNMENT alignof(max_align_t)

typedef struct Arena {
    unsigned char *buffer;
    size_t capacity;
    size_t offset;
} Arena;

/* Only meaningful for the arena it was taken from. */
typedef struct ArenaMark {
    size_t offset;
} ArenaMark;

/* The arena does not own `buffer`: the caller keeps it alive and releases it. */
void arena_init(Arena *arena, void *buffer, size_t capacity);

/* Returns NULL when `size` is 0 or when the request does not fit. */
void *arena_alloc(Arena *arena, size_t size);

/* `alignment` must be a non-zero power of two. Same NULL cases as arena_alloc. */
void *arena_alloc_aligned(Arena *arena, size_t size, size_t alignment);

/* Also returns NULL when `count * size` overflows. */
void *arena_alloc_array(Arena *arena, size_t count, size_t size, size_t alignment);

/* The memory is not zeroed. Aligned on alignof(T) rather than ARENA_DEFAULT_ALIGNMENT. */
#define ARENA_NEW(arena, T) ((T *)arena_alloc_aligned((arena), sizeof(T), alignof(T)))

#define ARENA_NEW_ARRAY(arena, T, count) \
    ((T *)arena_alloc_array((arena), (count), sizeof(T), alignof(T)))

/* Invalidates every pointer returned so far. */
void arena_reset(Arena *arena);

ArenaMark arena_mark(const Arena *arena);

/* Invalidates every pointer returned since `mark` was taken. */
void arena_rewind(Arena *arena, ArenaMark mark);

/* Counts the padding inserted for alignment, not only the requested sizes. */
size_t arena_used(const Arena *arena);

size_t arena_remaining(const Arena *arena);

#ifdef __cplusplus
}
#endif

#endif
