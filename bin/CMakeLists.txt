project (binary CXX)
FIND_PACKAGE(Boost COMPONENTS program_options CONFIG REQUIRED)

if(ENABLE_SYMBOLIC)
    target_compile_options (support PUBLIC -DMINIMC_SYMBOLIC)
endif(ENABLE_SYMBOLIC)

#add_subdirectory (interpreter)

add_executable (minimc minimc.cpp mc.cpp plugin.cpp options.cpp program_processing.cpp convert.cpp link.cpp
symex.cpp
symbolc.cpp
simulator.cpp
#mcall.cpp
)

target_link_libraries  (minimc minimclib ${Boost_LIBRARIES})
target_link_options (minimc PUBLIC "-Wl,--no-as-needed")

add_executable (minimc-link minimc.cpp link_main.cpp plugin.cpp options.cpp program_processing.cpp link.cpp)
target_compile_definitions (minimc-link PRIVATE MINIMC_LINK_DRIVER)
target_link_libraries (minimc-link minimclib ${Boost_LIBRARIES})
target_link_options (minimc-link PUBLIC "-Wl,--no-as-needed")

INSTALL (TARGETS minimc minimc-link)
