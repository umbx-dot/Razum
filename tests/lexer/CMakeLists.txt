set(LEX_COMPILER rzc)
if(CMAKE_CROSSCOMPILING AND NOT CMAKE_CROSSCOMPILING_EMULATOR)
    set(LEX_COMPILER "${RAZUM_ENCODER_BOOTSTRAP}")
endif()
set(LEX_FRONTEND "${PROJECT_SOURCE_DIR}/toolchain/frontend")
set(LEX_PROBE "${CMAKE_CURRENT_BINARY_DIR}/rzc-lex-razum${CMAKE_EXECUTABLE_SUFFIX}")
file(GLOB_RECURSE LEX_FRONTEND_SOURCES CONFIGURE_DEPENDS "${LEX_FRONTEND}/*.rz")
add_custom_command(
    OUTPUT "${LEX_PROBE}"
    COMMAND "${LEX_COMPILER}" "${LEX_FRONTEND}/probe/main.rz"
            -I "${LEX_FRONTEND}" -I "${LEX_FRONTEND}/host/${RAZUM_HOST}"
            --target "${RAZUM_HOST}" -O -o "${LEX_PROBE}"
    DEPENDS rzc "${LEX_COMPILER}" ${LEX_FRONTEND_SOURCES}
    VERBATIM
)
add_custom_target(rzc-lex-probe DEPENDS "${LEX_PROBE}")

set(LEX_COMMON arena_alloc arena_copy_text compile_error diagnostic_try fatal_error list_push read_file text_append_bytes)
list(TRANSFORM LEX_COMMON PREPEND "${PROJECT_SOURCE_DIR}/src/common/")
list(TRANSFORM LEX_COMMON APPEND ".c")
file(GLOB LEX_REFERENCE_SOURCES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/lexing/*.c")
add_executable(rzc-lex-reference EXCLUDE_FROM_ALL dump_reference.c ${LEX_COMMON} ${LEX_REFERENCE_SOURCES})
target_include_directories(rzc-lex-reference PRIVATE "${PROJECT_SOURCE_DIR}/src")
if(MSVC)
    target_compile_definitions(rzc-lex-reference PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(rzc-lex-reference PRIVATE /W4 /WX)
else()
    target_compile_options(rzc-lex-reference PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
set_target_properties(rzc-lex-reference PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/$<0:>")
add_custom_target(rzc-lexer-test DEPENDS rzc-lex-reference rzc-lex-probe)
