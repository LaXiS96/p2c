# Required input variables:
# - PREFIX: toolchain prefix, without trailing dash
# - OPENCM3_DIR: path to libopencm3 root directory
# - OPENCM3_TARGETS: targets to build, e.g. "stm32/f1"
# - OPENCM3_FAMILY: device family name, e.g. "STM32F1"
# - OPENCM3_DEVICE: full device part name, e.g. "STM32F103C8T6"

string(TOLOWER "${OPENCM3_FAMILY}" OPENCM3_FAMILY_lower)

set(OPENCM3_LIB "${OPENCM3_DIR}/lib/libopencm3_${OPENCM3_FAMILY_lower}.a")
set(OPENCM3_LDSCRIPT "${OPENCM3_DIR}/generated.${OPENCM3_DEVICE}.ld")

add_custom_target(libopencm3_ldscript
    COMMAND make -f "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ldscript.mk" ldscript
        PREFIX="${PREFIX}"
        OPENCM3_DIR="${OPENCM3_DIR}"
        DEVICE=${OPENCM3_DEVICE}
    WORKING_DIRECTORY ${OPENCM3_DIR}
    BYPRODUCTS ${OPENCM3_LDSCRIPT}
)

add_custom_target(libopencm3_build
    COMMAND make PREFIX="${PREFIX}-" TARGETS=${OPENCM3_TARGETS}
    WORKING_DIRECTORY "${OPENCM3_DIR}"
    BYPRODUCTS "${OPENCM3_LIB}"
)

add_library(libopencm3 STATIC IMPORTED GLOBAL)

set_target_properties(libopencm3 PROPERTIES IMPORTED_LOCATION "${OPENCM3_LIB}")

target_include_directories(libopencm3 INTERFACE "${OPENCM3_DIR}/include")

target_link_options(libopencm3 INTERFACE
    "-T${OPENCM3_LDSCRIPT}"
)

target_compile_definitions(libopencm3 INTERFACE
    ${OPENCM3_FAMILY}
    ${OPENCM3_DEVICE}
)

add_dependencies(libopencm3 libopencm3_build libopencm3_ldscript)
