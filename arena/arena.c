#include "arena.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

static inline bool is_power_of_two(size_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

void arena_init(Arena *arena, void *buffer, size_t capacity)
{
    assert(arena != NULL);
    assert(buffer != NULL);

    arena->buffer = buffer;
    arena->capacity = capacity;
    arena->offset = 0;
}

void *arena_alloc(Arena *arena, size_t size)
{
    return arena_alloc_aligned(arena, size, ARENA_DEFAULT_ALIGNMENT);
}

void *arena_alloc_aligned(Arena *arena, size_t size, size_t alignment)
{
    assert(arena != NULL);
    assert(is_power_of_two(alignment));

    if (size == 0) {
        return NULL;
    }

    /* The address is aligned, not the offset: the buffer itself may be misaligned. */
    uintptr_t current = (uintptr_t)(arena->buffer + arena->offset);
    size_t misalignment = (size_t)(current & (alignment - 1));
    size_t padding = misalignment == 0 ? 0 : alignment - misalignment;
    size_t remaining = arena->capacity - arena->offset;

    /* Checked by subtraction so that a huge `size` cannot wrap around. */
    if (padding > remaining || size > remaining - padding) {
        return NULL;
    }

    unsigned char *block = arena->buffer + arena->offset + padding;
    arena->offset += padding + size;
    return block;
}

void *arena_alloc_array(Arena *arena, size_t count, size_t size, size_t alignment)
{
    if (size != 0 && count > SIZE_MAX / size) {
        return NULL;
    }

    return arena_alloc_aligned(arena, count * size, alignment);
}

void arena_reset(Arena *arena)
{
    assert(arena != NULL);

    arena->offset = 0;
}

ArenaMark arena_mark(const Arena *arena)
{
    assert(arena != NULL);

    return (ArenaMark){ .offset = arena->offset };
}

void arena_rewind(Arena *arena, ArenaMark mark)
{
    assert(arena != NULL);
    /* A mark past the current offset was already released by a reset or an earlier rewind. */
    assert(mark.offset <= arena->offset);

    arena->offset = mark.offset;
}

size_t arena_used(const Arena *arena)
{
    assert(arena != NULL);

    return arena->offset;
}

size_t arena_remaining(const Arena *arena)
{
    assert(arena != NULL);

    return arena->capacity - arena->offset;
}
