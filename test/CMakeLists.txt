function(configure_dc_test target)
    target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR})
    if(WIN32)
        set_property(TARGET ${target} APPEND PROPERTY LINK_OPTIONS /STACK:8388608)
    endif()
    add_test(NAME ${target} COMMAND ${target})
    if(WIN32)
        set_tests_properties(${target} PROPERTIES ENVIRONMENT
            "PATH=$<TARGET_FILE_DIR:Qt6::Core>\;$<TARGET_FILE_DIR:yaml-cpp::yaml-cpp>\;$<TARGET_FILE_DIR:soem_interface>\;$ENV{SystemRoot}/System32\;$ENV{SystemRoot}/System32/Npcap")
    endif()
    set_tests_properties(${target} PROPERTIES TIMEOUT 120)
endfunction()

add_test(NAME DynamicxSoemPatchTests
    COMMAND "${CMAKE_COMMAND}"
        "-DSOURCE_ROOT=${CMAKE_SOURCE_DIR}"
        "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/soem-patch-tests"
        "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/SoemPatchTests.cmake")
set_tests_properties(DynamicxSoemPatchTests PROPERTIES TIMEOUT 30)

add_executable(DynamicxSoemPortTests SoemPortTests.cpp)
target_link_libraries(DynamicxSoemPortTests PRIVATE Qt6::Test soem)
configure_dc_test(DynamicxSoemPortTests)

add_executable(DynamicxApplicationRuntimeTests ApplicationRuntimeTests.cpp)
target_include_directories(DynamicxApplicationRuntimeTests PRIVATE ${PROJECT_SOURCE_DIR}/SOEM_interface/src)
target_link_libraries(DynamicxApplicationRuntimeTests PRIVATE Qt6::Test soem_interface)
configure_dc_test(DynamicxApplicationRuntimeTests)

# Exercise the real firmware workflow and FoE protocol with an in-memory slave.
enable_language(C)
add_executable(DynamicxFirmwareTests FirmwareTests.cpp
    ../SOEM_interface/src/SOEM_interface/SoemUtils.cpp
    ../SOEM_interface/src/SOEM_interface/ErrorText.cpp
    ../SOEM_interface/src/SOEM_interface/FirmwareFlashResult.cpp
    ../Backend/Flash/FlashService.cpp
    ../Backend/Ethercat/EthercatErrorMapper.cpp
    ${SOEM_FOE_SOURCE})
target_include_directories(DynamicxFirmwareTests PRIVATE ${PROJECT_SOURCE_DIR}/SOEM_interface/include)
target_compile_definitions(DynamicxFirmwareTests PRIVATE SOEM_INTERFACE_BUILD EC_FOE_BUSY_TIMEOUT_US=200000)
target_compile_features(DynamicxFirmwareTests PRIVATE cxx_std_17)
target_link_libraries(DynamicxFirmwareTests PRIVATE Qt6::Test soem)
configure_dc_test(DynamicxFirmwareTests)

# Formatting-only tests: no mock transfer and no hardware access.
add_executable(DynamicxFirmwareMessageTests FirmwareMessageTests.cpp)
target_link_libraries(DynamicxFirmwareMessageTests PRIVATE Qt6::Test soem_interface)
configure_dc_test(DynamicxFirmwareMessageTests)

# Explicit opt-in firmware download probe, excluded from CTest/CI.
add_executable(DynamicxFirmwareHardwareProbe FirmwareHardwareProbe.cpp)
target_link_libraries(DynamicxFirmwareHardwareProbe PRIVATE Qt6::Core soem_interface)

# Manual hardware probe: intentionally excluded from add_test()/CI execution.
add_executable(DynamicxCanfdHardwareProbe CanfdHardwareProbe.cpp)
target_link_libraries(DynamicxCanfdHardwareProbe PRIVATE dynamicx_backend)
if(WIN32)
    target_link_options(DynamicxCanfdHardwareProbe PRIVATE /STACK:8388608)
endif()

add_executable(DynamicxCanfdTests ../Backend/Canfd/tests/CanfdTests.cpp)
target_link_libraries(DynamicxCanfdTests PRIVATE Qt6::Test dynamicx_backend)
configure_dc_test(DynamicxCanfdTests)

foreach(imu_test IN ITEMS ImuMathTests ImuPipelineTests ImuControllerTests)
    add_executable(Dynamicx${imu_test} ${imu_test}.cpp)
    target_link_libraries(Dynamicx${imu_test} PRIVATE Qt6::Test dynamicx_backend)
    configure_dc_test(Dynamicx${imu_test})
endforeach()

add_executable(DynamicxDamiaoMitTests DamiaoMitTests.cpp)
target_link_libraries(DynamicxDamiaoMitTests PRIVATE Qt6::Test dynamicx_backend)
configure_dc_test(DynamicxDamiaoMitTests)

add_executable(DynamicxErrorLocalizationTests ErrorLocalizationTests.cpp)
target_link_libraries(DynamicxErrorLocalizationTests PRIVATE Qt6::Test dynamicx_backend)
configure_dc_test(DynamicxErrorLocalizationTests)

# Manual motor-free hardware probe; never executed by CTest.
add_executable(DynamicxDamiaoHardwareProbe DamiaoHardwareProbe.cpp)
target_link_libraries(DynamicxDamiaoHardwareProbe PRIVATE dynamicx_backend)
if(WIN32)
    target_link_options(DynamicxDamiaoHardwareProbe PRIVATE /STACK:8388608)
endif()

add_executable(DynamicxDcRuntimeTests DcRuntimeTests.cpp)
target_include_directories(DynamicxDcRuntimeTests PRIVATE ${PROJECT_SOURCE_DIR}/SOEM_interface/src)
target_link_libraries(DynamicxDcRuntimeTests PRIVATE Qt6::Test soem_interface)
configure_dc_test(DynamicxDcRuntimeTests)

add_executable(DynamicxDcControllerTests DcControllerTests.cpp)
target_link_libraries(DynamicxDcControllerTests PRIVATE Qt6::Test dynamicx_backend)
configure_dc_test(DynamicxDcControllerTests)

add_executable(DynamicxDcQuickTests QuickTestMain.cpp)
target_compile_definitions(DynamicxDcQuickTests PRIVATE
    QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml"
    DC_PROJECT_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
)
target_link_libraries(DynamicxDcQuickTests PRIVATE
    Qt6::QuickTest Qt6::Quick Qt6::QuickControls2
)
configure_dc_test(DynamicxDcQuickTests)
set_property(TEST DynamicxDcQuickTests APPEND PROPERTY ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen" "QT_QUICK_BACKEND=software" "QT_QUICK_CONTROLS_STYLE=Fusion" "QT_SCALE_FACTOR=1")

get_property(DC_QUICK_TEST_ENVIRONMENT TEST DynamicxDcQuickTests PROPERTY ENVIRONMENT)
foreach(scale IN ITEMS 1.25 1.5 2)
    string(REPLACE "." "_" scale_name "${scale}")
    set(test_name "DynamicxDcQuickTests_scale_${scale_name}")
    add_test(NAME ${test_name} COMMAND DynamicxDcQuickTests)
    set_tests_properties(${test_name} PROPERTIES
        TIMEOUT 120
        ENVIRONMENT "${DC_QUICK_TEST_ENVIRONMENT};QT_SCALE_FACTOR=${scale}")
endforeach()
