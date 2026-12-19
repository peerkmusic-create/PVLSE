# Fixed-ratio 64-bit filtering for offline sample-rate conversion.
function(pvlse_add_soxr)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/third_party/soxr")
    set(WITH_CR64 1)
    set(WITH_HI_PREC_CLOCK 1)
    set(HAVE_FENV_H 1)
    set(HAVE_STDBOOL_H 1)
    set(HAVE_STDINT_H 1)
    set(HAVE_LRINT 1)
    configure_file("${source}/soxr-config.h.in" "${CMAKE_CURRENT_BINARY_DIR}/soxr/soxr-config.h")
    add_library(PvlseSoXR STATIC
        "${source}/src/soxr.c" "${source}/src/data-io.c" "${source}/src/dbesi0.c"
        "${source}/src/filter.c" "${source}/src/fft4g64.c" "${source}/src/cr.c" "${source}/src/cr64.c")
    target_compile_definitions(PvlseSoXR PRIVATE SOXR_LIB)
    target_include_directories(PvlseSoXR PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/soxr" "${source}/src")
    target_link_libraries(PVLSE PRIVATE PvlseSoXR)
endfunction()
pvlse_add_soxr()
