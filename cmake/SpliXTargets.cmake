add_library(splix_core STATIC
    src/algo0x0d.cpp src/algo0x0e.cpp src/algo0x11.cpp
    src/algo0x13.cpp src/algo0x15.cpp src/band.cpp src/bandplane.cpp
    src/colors.cpp src/compress.cpp src/models.cpp src/page.cpp
    src/printer.cpp src/qpdl.cpp src/request.cpp)
target_compile_features(splix_core PUBLIC cxx_std_23)
splix_apply_hardening(splix_core)
target_include_directories(splix_core PUBLIC
    "${CMAKE_CURRENT_BINARY_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/include")
if(DISABLE_JBIG)
    target_compile_definitions(splix_core PUBLIC DISABLE_JBIG)
else()
    target_link_libraries(splix_core PUBLIC ${JBIG_LIBRARY})
    target_include_directories(splix_core PUBLIC "${JBIG_INCLUDE_DIR}")
endif()
if(DISABLE_BLACKOPTIM)
    target_compile_definitions(splix_core PUBLIC DISABLE_BLACKOPTIM)
endif()

add_library(splix_ipp STATIC src/ipp_driver.cpp src/ipp_job.cpp src/ipp_raster.cpp)
splix_apply_hardening(splix_ipp)
target_link_libraries(splix_ipp PUBLIC splix_core PkgConfig::PAPPL Threads::Threads)
add_executable(splix-printer-app src/ipp_main.cpp)
splix_apply_hardening(splix-printer-app)
target_link_libraries(splix-printer-app PRIVATE splix_ipp)

# Legacy queue adapters are separate so their PPD symbols and compiler
# exceptions cannot leak into the IPP application, even in a combined build.
if(SPLIX_LEGACY_FILTERS)
    add_library(splix_legacy STATIC src/document.cpp src/ppdfile.cpp
        src/legacy.cpp src/rendering.cpp)
    splix_apply_hardening(splix_legacy)
    target_compile_definitions(splix_legacy PUBLIC SPLIX_LEGACY_FILTERS)
    target_compile_options(splix_legacy PRIVATE -Wno-deprecated-declarations)
    target_link_libraries(splix_legacy PUBLIC splix_core splix_cache PkgConfig::CUPS)
    foreach(target IN ITEMS rastertoqpdl pstoqpdl)
        add_executable(${target} src/${target}.cpp)
        splix_apply_hardening(${target})
        target_link_libraries(${target} PRIVATE splix_legacy)
    endforeach()
    target_compile_definitions(pstoqpdl PRIVATE
        RASTERDIR="${SPLIX_FILTER_DIR}" RASTERTOQPDL="rastertoqpdl"
        GSTORASTER="gstoraster"
        CUPSPPD="${SPLIX_PPD_DIR}" CUPSPROFILE="${SPLIX_PROFILE_DIR}")
endif()

if(SPLIX_LEGACY_FILTERS OR BUILD_TESTING)
    add_library(splix_cache STATIC src/cache.cpp src/sp_semaphore.cpp)
    splix_apply_hardening(splix_cache)
    target_link_libraries(splix_cache PUBLIC splix_core Threads::Threads)
    if(DISABLE_THREADS)
        target_compile_definitions(splix_cache PUBLIC DISABLE_THREADS)
    else()
        target_compile_definitions(splix_cache PUBLIC THREADS=${THREADS} CACHESIZE=${CACHESIZE})
    endif()
endif()
