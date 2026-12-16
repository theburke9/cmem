add_library(cmem_arena arena.c arena.h)
add_library(cmem::arena ALIAS cmem_arena)
target_include_directories(cmem_arena PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(arena_test arena_test.c)
target_link_libraries(arena_test PRIVATE cmem::arena)
add_test(NAME arena COMMAND arena_test)
