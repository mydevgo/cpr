find_package(Python3 REQUIRED COMPONENTS Interpreter)
target_sources(cpr PRIVATE FaultInjection.cpp)
target_compile_definitions(cpr PRIVATE CPR_BUILD_QT_HTTP_SAFETY_TESTS=1)

add_executable(CprSetupFailureTest SetupFailureTest.cpp)
target_link_libraries(CprSetupFailureTest PRIVATE cpr::cpr)
target_compile_features(CprSetupFailureTest PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(CprSetupFailureTest PRIVATE /utf-8)
endif()
add_custom_command(TARGET CprSetupFailureTest POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_RUNTIME_DLLS:CprSetupFailureTest> $<TARGET_FILE_DIR:CprSetupFailureTest>
    COMMAND_EXPAND_LISTS)
add_test(NAME CprSetupFailureTest
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/verify_setup.py
        --exe $<TARGET_FILE:CprSetupFailureTest>
        --output ${CMAKE_BINARY_DIR}/validation/task-01/$<CONFIG>/cases.json)
set_tests_properties(CprSetupFailureTest PROPERTIES TIMEOUT 120)

add_executable(CprCallbackBoundaryTest CallbackBoundaryTest.cpp)
target_link_libraries(CprCallbackBoundaryTest PRIVATE cpr::cpr)
target_compile_features(CprCallbackBoundaryTest PRIVATE cxx_std_17)
target_include_directories(CprCallbackBoundaryTest PRIVATE "${PROJECT_SOURCE_DIR}/cpr")
if(MSVC)
    target_compile_options(CprCallbackBoundaryTest PRIVATE /utf-8)
endif()
add_custom_command(TARGET CprCallbackBoundaryTest POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_RUNTIME_DLLS:CprCallbackBoundaryTest> $<TARGET_FILE_DIR:CprCallbackBoundaryTest>
    COMMAND_EXPAND_LISTS)
add_test(NAME CprCallbackBoundaryTest
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/verify_setup.py
        --suite callback --exe $<TARGET_FILE:CprCallbackBoundaryTest>
        --output ${CMAKE_BINARY_DIR}/validation/task-02/$<CONFIG>/cases.json)
set_tests_properties(CprCallbackBoundaryTest PROPERTIES TIMEOUT 120)
