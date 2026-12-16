#include "arena.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BUFFER_SIZE 256

static int failure_count = 0;

/* Unlike assert, still runs when NDEBUG is defined. */
#define CHECK(condition)                                                                  \
    do {                                                                                  \
        if (!(condition)) {                                                               \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #condition); \
            failure_count++;                                                              \
        }                                                                                 \
    } while (0)

static bool is_aligned(const void *pointer, size_t alignment)
{
    return (uintptr_t)pointer % alignment == 0;
}

static void test_init_starts_empty(void)
{
    alignas(ARENA_DEFAULT_ALIGNMENT) unsigned char buffer[BUFFER_SIZE];
    Arena arena;

    arena_init(&arena, buffer, sizeof buffer);

    CHECK(arena_used(&arena) == 0);
    CHECK(arena_remaining(&arena) == sizeof buffer);
}

static void test_alloc_returns_disjoint_blocks(void)
{
    alignas(ARENA_DEFAULT_ALIGNMENT) unsigned char buffer[BUFFER_SIZE];
    Arena arena;
    arena_init(&arena, buffer, sizeof buffer);

    unsigned char *first = arena_alloc(&arena, 24);
    unsigned char *second = arena_alloc(&arena, 24);

    CHECK(first != NULL);
    CHECK(second != NULL);
    CHECK(second >= first + 24);

    memset(first, 0xAA, 24);
    memset(second, 0xBB, 24);
    for (size_t i = 0; i < 24; i++) {
        CHECK(first[i] == 0xAA);
    }
}

static void test_alloc_respects_default_alignment(void)
{
    alignas(ARENA_DEFAULT_ALIGNMENT) unsigned char buffer[BUFFER_SIZE];
    Arena arena;
    arena_init(&arena, buffer, sizeof buffer);

    void *first = arena_alloc(&arena, 1);
    void *second = arena_alloc(&arena, 1);

    CHECK(is_aligned(first, ARENA_DEFAULT_ALIGNMENT));
    CHECK(is_aligned(second, ARENA_DEFAULT_ALIGNMENT));
    CHECK(arena_used(&arena) == ARENA_DEFAULT_ALIGNMENT + 1);
}

static void test_alloc_aligned_on_misaligned_buffer(void)
{
    alignas(64) unsigned char buffer[BUFFER_SIZE];
    Arena arena;
    arena_init(&arena, buffer + 1, sizeof buffer - 1);

    unsigned char *block = arena_alloc_aligned(&arena, 8, 64);

    CHECK(block != NULL);
    CHECK(is_aligned(block, 64));
    CHECK(block == buffer + 64);
    CHECK(arena_used(&arena) == 63 + 8);
}

static void test_alloc_fills_exactly_then_fails(void)
{
    alignas(ARENA_DEFAULT_ALIGNMENT) unsigned char buffer[BUFFER_SIZE];
    Arena arena;
    arena_init(&arena, buffer, sizeof buffer);

    CHECK(arena_alloc(&arena, BUFFER_SIZE) == buffer);
    CHECK(arena_remaining(&arena) == 0);
    CHECK(arena_alloc(&arena, 1) == NULL);
    CHECK(arena_used(&arena) == BUFFER_SIZE);
}

static void test_failed_alloc_leaves_arena_untouched(void)
{
    alignas(ARENA_DEFAULT_ALIGNMENT) unsigned char buffer[BUFFER_SIZE];
    Arena arena;
    arena_init(&arena, buffer, sizeof buffer);
    arena_alloc(&arena, 1);

    size_t used_before = arena_used(&arena);

    CHECK(arena_alloc(&arena, BUFFER_SIZE) == NULL);
    CHECK(arena_alloc(&arena, SIZE_MAX) == NULL);
    CHECK(arena_alloc_aligned(&arena, 1, (size_t)1 << (sizeof(size_t) * 8 - 1)) == NULL);
    CHECK(arena_used(&arena) == used_before);
}

static void test_alloc_zero_returns_null(void)
{
    alignas(ARENA_DEFAULT_ALIGNMENT) unsigned char buffer[BUFFER_SIZE];
    Arena arena;
    arena_init(&arena, buffer, sizeof buffer);

    CHECK(arena_alloc(&arena, 0) == NULL);
    CHECK(arena_used(&arena) == 0);
}

static void test_reset_reuses_memory(void)
{
    alignas(ARENA_DEFAULT_ALIGNMENT) unsigned char buffer[BUFFER_SIZE];
    Arena arena;
    arena_init(&arena, buffer, sizeof buffer);

    void *before_reset = arena_alloc(&arena, 32);
    arena_alloc(&arena, 32);
    arena_reset(&arena);
    void *after_reset = arena_alloc(&arena, 32);

    CHECK(before_reset == after_reset);
    CHECK(arena_used(&arena) == 32);
}

static void test_rewind_releases_only_later_allocations(void)
{
    alignas(ARENA_DEFAULT_ALIGNMENT) unsigned char buffer[BUFFER_SIZE];
    Arena arena;
    arena_init(&arena, buffer, sizeof buffer);

    unsigned char *kept = arena_alloc(&arena, 16);
    memset(kept, 0xCC, 16);

    ArenaMark mark = arena_mark(&arena);
    void *released = arena_alloc(&arena, 16);
    arena_alloc(&arena, 16);
    arena_rewind(&arena, mark);

    CHECK(arena_used(&arena) == 16);
    CHECK(arena_alloc(&arena, 16) == released);
    for (size_t i = 0; i < 16; i++) {
        CHECK(kept[i] == 0xCC);
    }
}

typedef struct Vector3 {
    float x;
    float y;
    float z;
} Vector3;

typedef struct CacheLine {
    alignas(64) unsigned char bytes[8];
} CacheLine;

static void test_new_allocates_one_object(void)
{
    alignas(ARENA_DEFAULT_ALIGNMENT) unsigned char buffer[BUFFER_SIZE];
    Arena arena;
    arena_init(&arena, buffer, sizeof buffer);

    Vector3 *position = ARENA_NEW(&arena, Vector3);

    CHECK(position != NULL);
    CHECK(is_aligned(position, alignof(Vector3)));
    CHECK(arena_used(&arena) == sizeof(Vector3));

    *position = (Vector3){ .x = 1.0f, .y = 2.0f, .z = 3.0f };
    CHECK(position->y == 2.0f);
}

static void test_new_uses_type_alignment(void)
{
    alignas(64) unsigned char buffer[BUFFER_SIZE];
    Arena arena;
    arena_init(&arena, buffer + 1, sizeof buffer - 1);

    char *character = ARENA_NEW(&arena, char);
    CacheLine *line = ARENA_NEW(&arena, CacheLine);

    CHECK(character == (char *)buffer + 1);
    CHECK(line != NULL);
    CHECK(is_aligned(line, 64));
}

static void test_new_array_allocates_count_elements(void)
{
    alignas(ARENA_DEFAULT_ALIGNMENT) unsigned char buffer[BUFFER_SIZE];
    Arena arena;
    arena_init(&arena, buffer, sizeof buffer);

    int *numbers = ARENA_NEW_ARRAY(&arena, int, 10);

    CHECK(numbers != NULL);
    CHECK(is_aligned(numbers, alignof(int)));
    CHECK(arena_used(&arena) == 10 * sizeof(int));

    for (int i = 0; i < 10; i++) {
        numbers[i] = i * i;
    }
    CHECK(numbers[9] == 81);
}

static void test_new_array_fails_on_overflow(void)
{
    alignas(ARENA_DEFAULT_ALIGNMENT) unsigned char buffer[BUFFER_SIZE];
    Arena arena;
    arena_init(&arena, buffer, sizeof buffer);

    /* Chosen so that an unchecked product wraps around to 0. */
    CHECK(ARENA_NEW_ARRAY(&arena, uint16_t, SIZE_MAX / 2 + 1) == NULL);
    CHECK(ARENA_NEW_ARRAY(&arena, Vector3, SIZE_MAX) == NULL);
    CHECK(ARENA_NEW_ARRAY(&arena, int, 0) == NULL);
    CHECK(arena_used(&arena) == 0);
}

int main(void)
{
    test_init_starts_empty();
    test_alloc_returns_disjoint_blocks();
    test_alloc_respects_default_alignment();
    test_alloc_aligned_on_misaligned_buffer();
    test_alloc_fills_exactly_then_fails();
    test_failed_alloc_leaves_arena_untouched();
    test_alloc_zero_returns_null();
    test_reset_reuses_memory();
    test_rewind_releases_only_later_allocations();
    test_new_allocates_one_object();
    test_new_uses_type_alignment();
    test_new_array_allocates_count_elements();
    test_new_array_fails_on_overflow();

    if (failure_count > 0) {
        fprintf(stderr, "arena: %d check(s) failed\n", failure_count);
        return EXIT_FAILURE;
    }

    printf("arena: all tests passed\n");
    return EXIT_SUCCESS;
}
