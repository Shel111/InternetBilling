find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()
set(CMAKE_AUTORCC ON)
qt_add_executable(InternetBillingQt WIN32 main.cpp mainwindow.cpp mainwindow.h
    qt_converters.h revenuechart.cpp revenuechart.h resources/resources.qrc
    mainwindow.ui chargedialog.ui paymentdialog.ui subscriberdialog.ui tariffdialog.ui)
target_link_libraries(InternetBillingQt PRIVATE BillingSQLite Qt6::Widgets)
