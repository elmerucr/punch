cmake_minimum_required(VERSION 3.16)
project(physfs VERSION 3.2.0 LANGUAGES C)

# Enable Objective-C on Apple platforms for physfs_platform_apple.m
if(APPLE)
    enable_language(OBJC)
endif()

# Collect all C source files in this directory
file(GLOB PHYSFS_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
)

if(APPLE)
    list(APPEND PHYSFS_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/physfs_platform_apple.m"
    )
endif()

add_library(physfs STATIC ${PHYSFS_SOURCES})
add_library(physfs::physfs ALIAS physfs)

# Expose headers (SYSTEM prevents your app's strict warnings from firing inside physfs.h)
target_include_directories(physfs SYSTEM PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

# Enable archive formats (customize to keep only what you need)
target_compile_definitions(physfs PRIVATE
    PHYSFS_SUPPORTS_ZIP=1
    PHYSFS_SUPPORTS_7Z=1
    PHYSFS_SUPPORTS_GRP=1
    PHYSFS_SUPPORTS_HOG=1
    PHYSFS_SUPPORTS_MVL=1
    PHYSFS_SUPPORTS_WAD=1
    PHYSFS_SUPPORTS_QPAK=1
    PHYSFS_SUPPORTS_SLB=1
    PHYSFS_SUPPORTS_ISO9660=1
    PHYSFS_SUPPORTS_VDF=1
)

# Link required OS libraries
if(APPLE)
    find_library(FOUNDATION_LIB Foundation REQUIRED)
    find_library(IOKIT_LIB IOKit REQUIRED)
    target_link_libraries(physfs PRIVATE ${FOUNDATION_LIB} ${IOKIT_LIB})
elseif(UNIX AND NOT ANDROID)
    find_package(Threads REQUIRED)
    target_link_libraries(physfs PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
elseif(WIN32)
    target_link_libraries(physfs PRIVATE advapi32 shell32)
endif()
