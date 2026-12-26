if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    find_package(GTest CONFIG REQUIRED)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    find_program(IPPTOOL ipptool REQUIRED)

    function(splix_add_gtest target)
        add_executable(${target} ${ARGN})
        splix_apply_hardening(${target})
        target_link_libraries(${target} PRIVATE
            splix_cache splix_ipp
            GTest::gtest_main)
        if(SPLIX_LEGACY_FILTERS)
            target_link_libraries(${target} PRIVATE splix_legacy)
        endif()
        target_include_directories(${target} PRIVATE src)
        gtest_discover_tests(${target} PROPERTIES TIMEOUT 120)
    endfunction()

    include(GoogleTest)
    splix_add_gtest(splix_gtest
        tests/compression_characterization_test.cpp
        tests/splix_gtest.cpp)
    splix_add_gtest(protocol_characterization_test
        tests/protocol_characterization_test.cpp tests/ipp_driver_test.cpp)
    if(NOT DISABLE_THREADS)
        splix_add_gtest(cache_concurrency_test
            tests/cache_concurrency_test.cpp)
    endif()

    add_test(
        NAME package_identity
        COMMAND ${CMAKE_COMMAND}
            -DSPLIX_LEGACY_FILTERS=${SPLIX_LEGACY_FILTERS}
            -DSPLIX_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/package_identity_test.cmake)

    add_executable(model_catalog_test tests/model_catalog_test.cpp)
    target_link_libraries(model_catalog_test PRIVATE splix_core)
    splix_apply_hardening(model_catalog_test)
    add_test(NAME model_catalog COMMAND model_catalog_test)
    if(DISABLE_JBIG)
        set(ipp_flags --no-jbig)
    endif()
    add_test(NAME ipp_print_job COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/ipp_smoke.py"
        $<TARGET_FILE:splix-printer-app> ${ipp_flags})
    set_tests_properties(ipp_print_job PROPERTIES TIMEOUT 210)
    if(NOT SPLIX_LEGACY_FILTERS)
        return()
    endif()

    add_executable(raster_fixture tests/raster_fixture.cpp)
    target_link_libraries(raster_fixture PRIVATE splix_legacy)
    splix_apply_hardening(raster_fixture)
    add_test(NAME rastertoqpdl_usage COMMAND rastertoqpdl)
    set_tests_properties(rastertoqpdl_usage PROPERTIES
        PASS_REGULAR_EXPRESSION "Usage:")

    add_test(NAME pstoqpdl_usage COMMAND pstoqpdl)
    set_tests_properties(pstoqpdl_usage PROPERTIES
        PASS_REGULAR_EXPRESSION "Usage:")

    add_test(
        NAME driver_functional_raster
        COMMAND bash
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/functional_test.sh"
            "${CMAKE_CURRENT_BINARY_DIR}")
endif()
