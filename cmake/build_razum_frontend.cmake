set(FRONTEND_SOURCE "${PROJECT_SOURCE_DIR}/compiler/rzc/frontend")
file(GLOB FRONTEND_MODULES CONFIGURE_DEPENDS "${FRONTEND_SOURCE}/lexing/*.rz"
     "${FRONTEND_SOURCE}/parsing/*.rz" "${FRONTEND_SOURCE}/checking/*.rz"
     "${FRONTEND_SOURCE}/common/*.rz" "${FRONTEND_SOURCE}/doc/*.rz"
     "${FRONTEND_SOURCE}/format/*.rz" "${FRONTEND_SOURCE}/migrate/*.rz"
     "${FRONTEND_SOURCE}/optimizer/*.rz" "${FRONTEND_SOURCE}/verify/*.rz"
     "${FRONTEND_SOURCE}/safety/*.rz" "${FRONTEND_SOURCE}/analysis/*.rz"
     "${FRONTEND_SOURCE}/bridge/*.rz")
set(FRONTEND_OBJECT "${PROJECT_BINARY_DIR}/native_frontend.${ENCODER_EXTENSION}")
set(FRONTEND_HEADER "${PROJECT_BINARY_DIR}/native_frontend.h")
add_custom_command(
    OUTPUT "${FRONTEND_OBJECT}" "${FRONTEND_HEADER}"
    ${ENCODER_SEED_CHECK}
    COMMAND "${ENCODER_SEED}" "${FRONTEND_SOURCE}/bridge/lex_into.rz" -I "${FRONTEND_SOURCE}"
            ${ENCODER_TARGET_FLAGS} --object -O -o "${FRONTEND_OBJECT}"
    DEPENDS "${ENCODER_SEED}" "${ENCODER_SEED_RECORD}" ${ENCODER_SEED_VERIFIER} ${FRONTEND_MODULES}
            "${FRONTEND_SOURCE}/bridge/lex_into.rz"
    VERBATIM
)
set_source_files_properties("${FRONTEND_OBJECT}" PROPERTIES EXTERNAL_OBJECT TRUE)
target_sources(rzc PRIVATE "${FRONTEND_OBJECT}" "${FRONTEND_HEADER}")
target_include_directories(rzc PRIVATE "${PROJECT_BINARY_DIR}")
target_compile_definitions(rzc PRIVATE RAZUM_NATIVE_FRONTEND=1)
