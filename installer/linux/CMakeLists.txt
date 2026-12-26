find_program(ZIP_EXECUTABLE zip)
find_program(PYTHON_EXECUTABLE python3)

set(EXTENSION_DIRECTORY ${PROJECT_SOURCE_DIR}/editors/vscode)
file(READ ${EXTENSION_DIRECTORY}/package.json EXTENSION_MANIFEST)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${EXTENSION_DIRECTORY}/package.json)
string(JSON EXTENSION_VERSION GET "${EXTENSION_MANIFEST}" version)
string(JSON EXTENSION_NAME GET "${EXTENSION_MANIFEST}" name)
string(JSON EXTENSION_PUBLISHER GET "${EXTENSION_MANIFEST}" publisher)
set(SETUP ${CMAKE_BINARY_DIR}/razum-setup.sh)
set(SETUP_BIN ${CMAKE_CURRENT_BINARY_DIR}/razum-setup-bin)
set(RAZUM_LICENSE ${PROJECT_SOURCE_DIR}/LICENSE)
set(GUI_NOTICES ${PROJECT_SOURCE_DIR}/docs/linux-gui-notices.md)

set(VSIX_ARGUMENTS "")
set(VSIX_DEPENDENCY "")
if(RAZUM_TARGET STREQUAL "linux-riscv64")
    message(STATUS "VS Code has no RISC-V64 bundle target")
elseif(ZIP_EXECUTABLE AND PYTHON_EXECUTABLE)
    set(VSIX ${CMAKE_BINARY_DIR}/razum-${EXTENSION_VERSION}.vsix)
    file(GLOB_RECURSE EXTENSION_FILES CONFIGURE_DEPENDS ${EXTENSION_DIRECTORY}/*)
    add_custom_command(
        OUTPUT ${VSIX}
        COMMAND bash ${EXTENSION_DIRECTORY}/package.sh $<TARGET_FILE:rzc> ${CMAKE_BINARY_DIR} "${RAZUM_TARGET}"
        DEPENDS rzc rz "${RAZUM_RZ_IMAGE}" ${EXTENSION_FILES} ${RAZUM_LICENSE} ${GUI_NOTICES}
        VERBATIM
    )
    set(VSIX_ARGUMENTS ${VSIX} ${EXTENSION_PUBLISHER}.${EXTENSION_NAME})
    set(VSIX_DEPENDENCY ${VSIX})
else()
    message(STATUS "zip or python3 not found: razum-setup.sh will not contain the VS Code extension")
endif()

file(GLOB SETUP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/razum_setup/*.rz)
add_custom_command(
    OUTPUT ${SETUP_BIN}
    COMMAND $<TARGET_FILE:rzc> ${CMAKE_CURRENT_SOURCE_DIR}/razum_setup/main.rz
            --target "${RAZUM_TARGET}" -O -o "${SETUP_BIN}"
    DEPENDS rzc ${SETUP_SOURCES}
    VERBATIM
)

add_custom_command(
    OUTPUT ${SETUP}
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/make_setup.sh ${SETUP} ${SETUP_BIN} $<TARGET_FILE:rzc> "${RAZUM_RZ_EXECUTABLE}" ${PROJECT_SOURCE_DIR}/cmake/package/RazumConfig.cmake
            ${VSIX_ARGUMENTS}
    DEPENDS rzc rz "${RAZUM_RZ_IMAGE}" ${SETUP_BIN} ${VSIX_DEPENDENCY}
            ${CMAKE_CURRENT_SOURCE_DIR}/setup.sh ${CMAKE_CURRENT_SOURCE_DIR}/make_setup.sh
            ${PROJECT_SOURCE_DIR}/cmake/package/RazumConfig.cmake ${RAZUM_LICENSE} ${GUI_NOTICES}
    VERBATIM
)
add_custom_target(razum-setup DEPENDS ${SETUP})
