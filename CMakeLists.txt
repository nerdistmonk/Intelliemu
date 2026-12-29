cmake_minimum_required(VERSION 3.16)

project(freeintv C)

option(INTELLIEMU_STANDALONE "Build the SDL3 standalone frontend" ON)
option(INTELLIEMU_TESTS "Build the headless replay test runner" OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(INTELLIEMU_ANALYZER "Run GCC -fanalyzer while building (slow)" OFF)
option(INTELLIEMU_SANITIZE "Build with AddressSanitizer and UBSan (slow)" OFF)

# CMake's Release default is -O3; releases are built with -O2
string(REPLACE "-O3" "-O2" CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE}")

add_compile_options(-Wall -Wextra -Wshadow -Wduplicated-cond -Wduplicated-branches -Wlogical-op)
if(INTELLIEMU_ANALYZER)
    add_compile_options(-fanalyzer)
endif()
if(INTELLIEMU_SANITIZE)
    set(SANITIZE_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=all)
    add_compile_options(${SANITIZE_FLAGS} -fno-omit-frame-pointer -g)
    add_link_options(${SANITIZE_FLAGS})
endif()

set(LIBRETRO_COMMON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/deps/libretro-common)

add_library(freeintv_libretro SHARED
    src/libretro.c
    src/intv.c
    src/memory.c
    src/ecs.c
    src/cp1610.c
    src/cart.c
    src/bankswitch.c
    src/controller.c
    src/osd.c
    src/ivoice.c
    src/psg.c
    src/stic.c
    ${LIBRETRO_COMMON_DIR}/file/file_path.c
    ${LIBRETRO_COMMON_DIR}/file/file_path_io.c
    ${LIBRETRO_COMMON_DIR}/compat/compat_posix_string.c
    ${LIBRETRO_COMMON_DIR}/compat/compat_snprintf.c
    ${LIBRETRO_COMMON_DIR}/compat/compat_strl.c
    ${LIBRETRO_COMMON_DIR}/compat/fopen_utf8.c
    ${LIBRETRO_COMMON_DIR}/encodings/encoding_utf.c
    ${LIBRETRO_COMMON_DIR}/streams/file_stream.c
    ${LIBRETRO_COMMON_DIR}/time/rtime.c
    ${LIBRETRO_COMMON_DIR}/vfs/vfs_implementation.c
)

set_target_properties(freeintv_libretro PROPERTIES
    OUTPUT_NAME intelliemu
    PREFIX ""
    C_STANDARD 17
    C_EXTENSIONS ON
)

target_include_directories(freeintv_libretro PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${LIBRETRO_COMMON_DIR}/include
)

target_compile_definitions(freeintv_libretro PRIVATE __LIBRETRO__)

target_compile_options(freeintv_libretro PRIVATE
    -Wpointer-arith -Wbad-function-cast -Wcast-align -Waggregate-return
    -Wstrict-prototypes -Wformat-security -Wwrite-strings
    -Wdisabled-optimization -fstrict-aliasing
)

execute_process(
    COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE GIT_RESULT
)
if(GIT_RESULT EQUAL 0)
    target_compile_definitions(freeintv_libretro PRIVATE "GIT_VERSION=\" ${GIT_HASH}\"")
endif()

target_link_options(freeintv_libretro PRIVATE
    -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/link.T
    -Wl,--no-undefined
)
target_link_libraries(freeintv_libretro PRIVATE m)

if(INTELLIEMU_TESTS)
    add_executable(replay tests/replay.c)
    target_include_directories(replay PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${LIBRETRO_COMMON_DIR}/include
    )
    target_link_libraries(replay PRIVATE ${CMAKE_DL_LIBS})
endif()

if(INTELLIEMU_STANDALONE)
    find_package(SDL3 3.2.0 CONFIG REQUIRED)

    add_executable(intelliemu
        standalone/main.c
        standalone/config.c
        standalone/bios.c
        standalone/controls.c
        standalone/core.c
        standalone/input.c
        standalone/recent.c
        standalone/menu.c
        standalone/remap.c
        standalone/xbrz.c
    )

    set_target_properties(intelliemu PROPERTIES
        C_STANDARD 11
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS ON
    )

    target_include_directories(intelliemu PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/standalone
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${LIBRETRO_COMMON_DIR}/include
    )

    target_link_libraries(intelliemu PRIVATE SDL3::SDL3)
    target_compile_definitions(intelliemu PRIVATE
        "DEFAULT_CORE=\"$<TARGET_FILE:freeintv_libretro>\""
    )

    add_custom_command(TARGET intelliemu POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/Assets/gamecontrollerdb.txt
            $<TARGET_FILE_DIR:intelliemu>/gamecontrollerdb.txt
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE
            $<TARGET_FILE_DIR:intelliemu>/LICENSE
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/README.md
            $<TARGET_FILE_DIR:intelliemu>/README.md
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/USER_GUIDE.md
            $<TARGET_FILE_DIR:intelliemu>/USER_GUIDE.md
    )
endif()
