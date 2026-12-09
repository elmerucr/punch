add_subdirectory(lua-5.5.1/src/)
add_subdirectory(physfs-release-3.2.0/src/)
add_subdirectory(resid-0.16/)

add_library(system STATIC
    analog.cpp
    host.cpp
    proton.cpp
    storage.cpp
    sound.cpp
    stats.cpp
    system.cpp
    timer.cpp
    vdc.cpp
)

target_link_libraries(system resid)
