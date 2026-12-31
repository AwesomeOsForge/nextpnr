# Qt-free, Python-free UGDF scene library (native + WASM32)
enable_language(C)
add_library(nextpnr_ugdf_scene STATIC
    ugdf_scene_core.c
    ugdf_scene_abi.h
)
target_include_directories(nextpnr_ugdf_scene PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(nextpnr_ugdf_scene PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED YES
    LINKER_LANGUAGE C
)
if (CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(nextpnr_ugdf_scene PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
