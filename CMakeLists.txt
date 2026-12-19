# SPDX-License-Identifier: MPL-2.0
cmake_minimum_required(VERSION 3.14.0)
project(rtg3d.library LANGUAGES C VERSION 1.1)

set(CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(CPM-init)
get_verstring(VERSTRING)

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${CMAKE_SOURCE_DIR}/install" CACHE PATH "Install path" FORCE)
endif()

sfdc(sfd/rtg3d_lib.sfd)
target_include_directories(rtg3d INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")

add_executable(rtg3d.library src/main.c)
target_compile_definitions(rtg3d.library PRIVATE
    VERSION_STRING="${VERSTRING}"
    LIBRARY_VERSION=${PROJECT_VERSION_MAJOR}
    LIBRARY_REVISION=${PROJECT_VERSION_MINOR}
    LIBRARY_NAME="${PROJECT_NAME}"
)
target_compile_options(rtg3d.library PRIVATE -Os -m68040 -fomit-frame-pointer
    -ffreestanding -fno-builtin -fno-common -Wall -Wextra -Werror)
set_property(TARGET rtg3d.library APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ldscript.lds")
target_link_options(rtg3d.library PRIVATE -m68020 -nostdlib -nostartfiles -s
    "-Wl,-T${CMAKE_CURRENT_SOURCE_DIR}/ldscript.lds"
    "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/rtg3d.library.map")
target_link_libraries(rtg3d.library PRIVATE rtg3d gcc)

check_rom(rtg3d.library rtg3d.library)

add_executable(RTG3DRegistryTest EXCLUDE_FROM_ALL tests/registry.c)
target_compile_options(RTG3DRegistryTest PRIVATE -Os -m68040 -Wall -Wextra -Werror -Wno-unused-parameter)
target_link_libraries(RTG3DRegistryTest PRIVATE rtg3d)

add_executable(RTG3DDrawableTest EXCLUDE_FROM_ALL tests/drawable.c)
target_compile_options(RTG3DDrawableTest PRIVATE -Os -m68040 -Wall -Wextra -Werror)
target_link_libraries(RTG3DDrawableTest PRIVATE rtg3d)

add_executable(RTG3DImageTargetTest EXCLUDE_FROM_ALL tests/image_target.c)
target_compile_options(RTG3DImageTargetTest PRIVATE -Os -m68040 -Wall -Wextra -Werror)
target_link_libraries(RTG3DImageTargetTest PRIVATE rtg3d)

enable_testing()
add_test(NAME rtg3d_abi COMMAND "${CMAKE_COMMAND}"
    "-DRTG3D_PRAGMAS=${CMAKE_CURRENT_BINARY_DIR}/include/pragmas/rtg3d_pragmas.h"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_abi.cmake")

install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/rtg3d.library" DESTINATION Libs)
install(FILES include/rtg3d/driver.h include/rtg3d/window.h DESTINATION include/rtg3d)
install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/include/" DESTINATION include)
install(FILES sfd/rtg3d_lib.sfd DESTINATION Developer/sfd)
install(FILES LICENSE README.md DESTINATION Documentation/rtg3d.library)
