cmake_minimum_required(VERSION 3.21)
project(InternetBilling VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    add_compile_options(/utf-8)
endif()
find_package(Qt6 REQUIRED COMPONENTS Widgets Sql)
qt_standard_project_setup()
set(CMAKE_AUTORCC ON)
add_library(storage STATIC src/database/demo.cpp src/database/demo.h
    src/database/storage.cpp
    src/database/storage.h
    src/domain/domain.h
    src/pricing/pricing.cpp
    src/pricing/pricing.h
    src/reports/report.cpp
    src/reports/report.h
    src/services/facade.cpp
    src/services/facade.h
    src/services/services.cpp
    src/services/services.h
    src/states/state.cpp
    src/states/state.h)
target_include_directories(storage PUBLIC src/domain src/database src/pricing src/states src/services src/reports)
target_link_libraries(storage PUBLIC Qt6::Sql)

add_library(billing_ui STATIC src/ui/revenuechart.cpp src/ui/revenuechart.h
    src/ui/chargedialog.ui
    src/ui/mainwindow.cpp
    src/ui/mainwindow.h
    src/ui/mainwindow.ui
    src/ui/paymentdialog.ui
    src/ui/subscriberdialog.ui
    src/ui/tariffdialog.ui)
target_include_directories(billing_ui PUBLIC src/ui)
target_link_libraries(billing_ui PUBLIC Qt6::Widgets storage)
qt_add_executable(InternetBilling WIN32 src/main.cpp resources/resources.qrc)
target_link_libraries(InternetBilling PRIVATE billing_ui)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(storage_test tests/storage_test.cpp)
    target_link_libraries(storage_test PRIVATE Qt6::Test storage)
    add_test(NAME storage COMMAND storage_test)
    qt_add_executable(window_test tests/window_test.cpp resources/resources.qrc)
    target_link_libraries(window_test PRIVATE Qt6::Test billing_ui)
    add_test(NAME window COMMAND window_test -platform offscreen)
endif()
