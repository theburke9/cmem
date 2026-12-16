# cmem

A small collection of memory allocators written in C11, meant to be read.

Each allocator lives in its own folder with its interface, its implementation
and its tests, and nothing else. No allocator depends on another, so any of
them can be read (or copied into another project) on its own.

## Layout

```
cmem/
├── CMakeLists.txt
├── README.md
└── arena/
    ├── CMakeLists.txt
    ├── arena.h          interface
    ├── arena.c          implementation
    └── arena_test.c     tests
```

## Allocators

| Allocator | Folder   | Frees                    | Status |
|-----------|----------|--------------------------|--------|
| Arena     | `arena/` | everything at once       | done   |

### Arena

Also called a *linear* or *bump* allocator. The arena is handed a block of
memory and keeps a single offset into it. Allocating moves the offset forward
(after padding it for alignment); there is no way to free a single block.
Memory is given back all at once with `arena_reset`, or back to a saved
position with `arena_mark` / `arena_rewind`.

```
buffer   [ block A |pad| block B | block C |          free          ]
          ^                                 ^                        ^
          0                               offset                 capacity
```

```c
#include "arena.h"

unsigned char memory[4096];
Arena arena;
arena_init(&arena, memory, sizeof memory);

typedef struct Player { float x, y; int health; } Player;

Player *player = ARENA_NEW(&arena, Player);
int *numbers = ARENA_NEW_ARRAY(&arena, int, 100);

ArenaMark mark = arena_mark(&arena);
char *scratch = arena_alloc(&arena, 512);
/* ... temporary work with scratch ... */
arena_rewind(&arena, mark);   /* scratch is released, player and numbers are kept */

arena_reset(&arena);          /* everything is released */
```

- **Allocation:** O(1), a few arithmetic operations and a bounds check.
- **Release:** O(1), regardless of how many blocks were allocated.
- **Overhead:** no header per block, only the alignment padding.
- **Trade-off:** blocks cannot be freed individually, so the arena fits data
  that shares a lifetime: a frame in a game loop, a request in a server, a
  compiler pass, a parser's AST.

`ARENA_NEW` and `ARENA_NEW_ARRAY` return a typed pointer aligned on the type's
own alignment, so a `char` does not pay the padding of `max_align_t`. The
array version returns `NULL` instead of wrapping around when `count * sizeof(T)`
overflows. Like `arena_alloc`, neither zeroes the memory.

The arena does not own its buffer: it can sit on the stack, in static memory
or in memory obtained from `malloc`, and releasing it remains the caller's job.

## Build and test

Requires CMake 3.20+ and a C11 compiler.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Code conventions

- Comments are written in English and only lift ambiguities (ownership,
  edge cases, preconditions); they do not paraphrase the code.
- `snake_case` for variables and functions.
- `UPPER_CASE` for constants, enum values and preprocessor macros.
- `PascalCase` for structs.
