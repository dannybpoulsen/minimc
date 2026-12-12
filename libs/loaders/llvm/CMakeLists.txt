add_library (llvmloader SHARED loader.cpp context.cpp)
target_link_libraries (llvmloader PUBLIC loaderinter support model util PUBLIC llvm13)


INSTALL (TARGETS llvmloader)
add_library(MiniMC::llvmloader ALIAS llvmloader)

#add_executable(llvm_loader_tests tests.cpp)
#target_link_libraries(llvm_loader_tests PRIVATE doctest model llvmloader whileyloader)
#add_test(NAME LLVM_LOADER COMMAND llvm_loader_tests)
