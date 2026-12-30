cmake_minimum_required(VERSION 3.16)

# This directory is also a standalone CMake project so techDM's backend can
# be compiled and tested without pulling the full wlroots desktop stack.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(techdm VERSION 0.1.0 LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    find_package(Qt6 REQUIRED COMPONENTS Core)
    find_package(PkgConfig REQUIRED)
endif()

pkg_check_modules(PAM REQUIRED IMPORTED_TARGET pam)

add_executable(techdm
    main.cpp
    SessionCatalog.cpp
    SessionCatalog.h
    PamSession.cpp
    PamSession.h
)
target_link_libraries(techdm PRIVATE Qt6::Core PkgConfig::PAM)
target_include_directories(techdm PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
install(TARGETS techdm RUNTIME DESTINATION bin)
