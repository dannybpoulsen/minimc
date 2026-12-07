
add_executable (symbol symbol.cpp)
target_link_libraries (symbol doctest model)

add_executable (simplifier simplifier.cpp)
target_link_libraries (simplifier doctest model)

add_executable (linker linker.cpp)
target_link_libraries (linker doctest model)


add_test(NAME MODEL_SYMBOL COMMAND symbol)
add_test(NAME MODEL_SIMPLIFY COMMAND simplifier)
add_test(NAME MODEL_LINKER COMMAND linker)

add_subdirectory (analysis)


add_executable (VIL VIL.cpp)
target_link_libraries (VIL model)

