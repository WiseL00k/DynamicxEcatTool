cmake_minimum_required(VERSION 3.16)

set(version_file "${CMAKE_CURRENT_SOURCE_DIR}/packaging/VERSION")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${version_file}")
file(READ "${version_file}" app_version)
string(STRIP "${app_version}" app_version)
project(DynamicxEcatTool VERSION "${app_version}" LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(BUILD_TESTING "Build the automated tests" OFF)

find_package(Qt6 REQUIRED COMPONENTS Core Quick QuickControls2)
find_package(yaml-cpp CONFIG REQUIRED)

include(CTest)
if(TARGET yaml-cpp AND NOT TARGET yaml-cpp::yaml-cpp)
    add_library(yaml-cpp::yaml-cpp ALIAS yaml-cpp)
endif()

add_subdirectory(SOEM)
include(cmake/SoemPortSynchronization.cmake)
include(cmake/SoemFoeDiagnostics.cmake)
add_subdirectory(SOEM_interface)

set(APP_QML_FILES
    qml/Main.qml
    qml/adapters/LogUiAdapter.qml
    qml/adapters/SessionUiAdapter.qml
    qml/components/AppButton.qml
    qml/components/AppChevron.qml
    qml/components/AppTabBar.qml
    qml/components/AppTabButton.qml
    qml/components/AppTextField.qml
    qml/components/AppSpinBox.qml
    qml/components/AppSwitch.qml
    qml/components/AppComboBox.qml
    qml/components/CanfdChannelConfig.qml
    qml/components/CanfdPdoView.qml
    qml/components/FlashProgressView.qml
    qml/components/ImuOrientation.qml
    qml/components/ImuTrend.qml
    qml/components/LogDock.qml
    qml/components/NicSelector.qml
    qml/components/PanelCard.qml
    qml/components/SideNavButton.qml
    qml/components/StatusBadge.qml
    qml/dialogs/ConfirmDialog.qml
    qml/dialogs/ErrorPopup.qml
    qml/pages/BusConfigurationPage.qml
    qml/pages/DebugPage.qml
    qml/pages/DcTestPage.qml
    qml/pages/Ecat2CanfdPage.qml
    qml/pages/ImuPage.qml
    qml/pages/ParamsConfigPage.qml
    qml/pages/TestPage.qml
    qml/panels/MITConfigPanel.qml
    qml/theme/DesignTokens.qml
    qml/theme/ThemeModeControl.qml
)

# Keep the QML module root at qml/ so Main.qml and icon URLs stay stable.
foreach(qml_file IN LISTS APP_QML_FILES)
    string(REGEX REPLACE "^qml/" "" qml_resource_path "${qml_file}")
    set_source_files_properties("${qml_file}" PROPERTIES
        QT_RESOURCE_ALIAS "${qml_resource_path}"
    )
endforeach()

set(APP_QML_RESOURCES
    icons/logo-mark.svg
    icons/test.svg
    icons/debug.svg
    icons/dc.svg
    icons/imu.svg
    icons/motor.svg
    icons/bus.svg
    icons/canfd.svg
    icons/terminal.svg
    icons/chevron-left.svg
    icons/chevron-right.svg
)

set(DYNAMICX_BACKEND_SOURCES
    Backend/Ethercat/ApplicationSession.cpp
    Backend/Ethercat/ApplicationSession.h
    Backend/Imu/ImuController.cpp
    Backend/Imu/ImuController.h
    Backend/Imu/ImuProtocol.cpp
    Backend/Imu/ImuProtocol.h
    Backend/Imu/ImuFusion.cpp
    Backend/Imu/ImuFusion.h
    Backend/Imu/ImuMailbox.cpp
    Backend/Imu/ImuMailbox.h
    Backend/Imu/ImuPipeline.cpp
    Backend/Imu/ImuPipeline.h
    Backend/Canfd/Ecat2CanfdController.cpp
    Backend/Canfd/Ecat2CanfdController.h
    Backend/Canfd/CanfdSession.cpp
    Backend/Canfd/CanfdSession.h
    Backend/Canfd/CanfdProtocol.cpp
    Backend/Canfd/CanfdProtocol.h
    Backend/Canfd/CanFrameModel.cpp
    Backend/Canfd/CanFrameModel.h
    Backend/Dc/DcTestController.cpp
    Backend/Dc/DcTestController.h
    Backend/Commands/MitMotorCommand.cpp
    Backend/Commands/MitMotorCommand.h
    Backend/Commands/DamiaoMitController.cpp
    Backend/Commands/DamiaoMitController.h
    Backend/Config/ConfigurationParserBase.cpp
    Backend/Config/ConfigurationParserBase.h
    Backend/Config/DxSlaveConfigurationParser.cpp
    Backend/Config/DxSlaveConfigurationParser.h
    Backend/Config/EcatSlaveConfigurationParser.cpp
    Backend/Config/EcatSlaveConfigurationParser.h
    Backend/Ethercat/BusSessionCoordinator.cpp
    Backend/Ethercat/BusSessionCoordinator.h
    Backend/Ethercat/EthercatBackend.cpp
    Backend/Ethercat/EthercatBackend.h
    Backend/Ethercat/EthercatErrorMapper.cpp
    Backend/Ethercat/EthercatErrorMapper.h
    Backend/Ethercat/EthercatMasterController.cpp
    Backend/Ethercat/EthercatMasterController.h
    Backend/Ethercat/EthercatSlaveLoader.cpp
    Backend/Ethercat/EthercatSlaveLoader.h
    Backend/Ethercat/SlaveTypes.cpp
    Backend/Ethercat/SlaveTypes.h
    Backend/Ethercat/MitSlaveController.cpp
    Backend/Ethercat/MitSlaveController.h
    Backend/Ethercat/SdoConfigMapper.cpp
    Backend/Ethercat/SdoConfigMapper.h
    Backend/Explorer/EsiParser.cpp
    Backend/Explorer/EsiParser.h
    Backend/Explorer/EsiRepository.cpp
    Backend/Explorer/EsiRepository.h
    Backend/Explorer/EthercatExplorerController.cpp
    Backend/Explorer/EthercatExplorerController.h
    Backend/Explorer/ExplorerModels.cpp
    Backend/Explorer/ExplorerModels.h
    Backend/Explorer/ExplorerTypes.cpp
    Backend/Explorer/ExplorerTypes.h
    Backend/Explorer/PdoValueCodec.cpp
    Backend/Explorer/PdoValueCodec.h
    Backend/Ethercat/Slaves/EcatSlaveFactory.cpp
    Backend/Ethercat/Slaves/EcatSlaveFactory.h
    Backend/Ethercat/Slaves/MitEcatSlave.cpp
    Backend/Ethercat/Slaves/MitEcatSlave.h
    Backend/Ethercat/Slaves/RmEcatSlave.cpp
    Backend/Ethercat/Slaves/RmEcatSlave.h
    Backend/Flash/FlashService.cpp
    Backend/Flash/FlashService.h
    Backend/Models/DeviceStatusModel.h
    Backend/Monitor/EthercatMonitorController.cpp
    Backend/Monitor/EthercatMonitorController.h
    Backend/Monitor/EthercatMonitorWorker.cpp
    Backend/Monitor/EthercatMonitorWorker.h
    Backend/Network/NetworkAdapterService.cpp
    Backend/Network/NetworkAdapterService.h
)

add_library(dynamicx_backend STATIC
    ${DYNAMICX_BACKEND_SOURCES}
)

target_include_directories(dynamicx_backend
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/SOEM_interface/include
)

target_link_libraries(dynamicx_backend
    PUBLIC
        Qt6::Core
        yaml-cpp::yaml-cpp
        soem_interface
)

qt_add_executable(DynamicxEcatTool
    main.cpp
    App/ApplicationBootstrap.cpp
    App/ApplicationBootstrap.h
    resources.qrc
    icons.rc
)

target_compile_definitions(DynamicxEcatTool PRIVATE
    DYNAMICX_APP_VERSION="${PROJECT_VERSION}"
)
if(WIN32)
    set_source_files_properties(icons.rc PROPERTIES COMPILE_DEFINITIONS
        "APP_VERSION_MAJOR=${PROJECT_VERSION_MAJOR};APP_VERSION_MINOR=${PROJECT_VERSION_MINOR};APP_VERSION_PATCH=${PROJECT_VERSION_PATCH}")
endif()

qt_policy(SET QTP0001 OLD)
qt_add_qml_module(DynamicxEcatTool
    URI DynamicxEcatToolQml
    VERSION 1.0
    QML_FILES ${APP_QML_FILES}
    RESOURCES ${APP_QML_RESOURCES}
)

set_target_properties(DynamicxEcatTool PROPERTIES
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_include_directories(DynamicxEcatTool
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(DynamicxEcatTool
    PRIVATE
        Qt6::Core
        Qt6::Quick
        Qt6::QuickControls2
        dynamicx_backend
)

include(GNUInstallDirs)
install(TARGETS DynamicxEcatTool
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

add_custom_command(TARGET DynamicxEcatTool POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:soem_interface>
        $<TARGET_FILE_DIR:DynamicxEcatTool>
    COMMAND ${CMAKE_COMMAND} -E make_directory
        $<TARGET_FILE_DIR:DynamicxEcatTool>/release
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:soem_interface>
        $<TARGET_FILE_DIR:DynamicxEcatTool>/release
)

# On Windows an implementation-only DLL change need not update its import
# library. Rerun the application's staging step when the runtime itself changes.
if(WIN32)
    set_property(TARGET DynamicxEcatTool APPEND PROPERTY LINK_DEPENDS "$<TARGET_FILE:soem_interface>")
endif()

if(WIN32)
    get_target_property(YAML_LIBRARY_TYPE yaml-cpp::yaml-cpp TYPE)
    if(YAML_LIBRARY_TYPE STREQUAL "SHARED_LIBRARY")
        add_custom_command(TARGET DynamicxEcatTool POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:yaml-cpp::yaml-cpp>
                $<TARGET_FILE_DIR:DynamicxEcatTool>
        )
    endif()

    # Used by the local launcher to verify exactly which build and DLLs it runs.
    file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/local-runtime-$<CONFIG>.json" CONTENT
"{\n  \"sourceDirectory\": \"${CMAKE_SOURCE_DIR}\",\n  \"executable\": \"$<TARGET_FILE:DynamicxEcatTool>\",\n  \"soemLibrary\": \"$<TARGET_FILE:soem_interface>\",\n  \"yamlLibrary\": \"$<TARGET_FILE:yaml-cpp::yaml-cpp>\",\n  \"qtBinDirectory\": \"$<TARGET_FILE_DIR:Qt6::Core>\"\n}\n")
endif()

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickTest)
    add_subdirectory(test)
endif()
