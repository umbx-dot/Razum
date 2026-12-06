set(LEXER_SOURCE "${PROJECT_SOURCE_DIR}/toolchain/frontend")
file(GLOB LEXER_MODULES CONFIGURE_DEPENDS "${LEXER_SOURCE}/lexing/*.rz")
set(LEXER_OBJECT "${PROJECT_BINARY_DIR}/native_lexer.${ENCODER_EXTENSION}")
set(LEXER_HEADER "${PROJECT_BINARY_DIR}/native_lexer.h")
add_custom_command(
    OUTPUT "${LEXER_OBJECT}" "${LEXER_HEADER}"
    ${ENCODER_SEED_CHECK}
    COMMAND "${ENCODER_SEED}" "${LEXER_SOURCE}/bridge/lex_into.rz" -I "${LEXER_SOURCE}"
            ${ENCODER_TARGET_FLAGS} --object -O -o "${LEXER_OBJECT}"
    DEPENDS "${ENCODER_SEED}" "${ENCODER_SEED_RECORD}" ${ENCODER_SEED_VERIFIER} ${LEXER_MODULES}
            "${LEXER_SOURCE}/bridge/lex_into.rz"
    VERBATIM
)
set_source_files_properties("${LEXER_OBJECT}" PROPERTIES EXTERNAL_OBJECT TRUE)
target_sources(rzc PRIVATE "${LEXER_OBJECT}" "${LEXER_HEADER}")
target_include_directories(rzc PRIVATE "${PROJECT_BINARY_DIR}")
target_compile_definitions(rzc PRIVATE RAZUM_FRONTEND_LEXER=1)
