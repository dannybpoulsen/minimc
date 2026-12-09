

add_library (whileyloader SHARED loader.cpp  compiler.cpp)
target_link_libraries (whileyloader PUBLIC loaderinter model)
target_link_libraries (whileyloader PRIVATE Whiley::whiley)

target_include_directories (whileyloader PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

INSTALL (TARGETS whileyloader)
add_library(MiniMC::whileyloader ALIAS whileyloader)

add_executable(whiley_loader_tests tests.cpp)
target_include_directories(whiley_loader_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(whiley_loader_tests PRIVATE doctest model whileyloader Whiley::whiley)
add_test(NAME WHILEY_LOADER COMMAND whiley_loader_tests)
