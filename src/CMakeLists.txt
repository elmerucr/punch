add_subdirectory(lua-5.5.1/src/)
add_subdirectory(physfs-release-3.2.0/src/)

add_library(system STATIC
    host.cpp
    nerve.cpp
    storage.cpp
    system.cpp
    timer.cpp
    vdc.cpp
)
