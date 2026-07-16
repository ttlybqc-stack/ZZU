cmake_minimum_required(VERSION 3.16)

project(xiaoxueqi791 VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Sql Network PrintSupport Charts)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Sql Network PrintSupport Charts)

set(PROJECT_SOURCES
        main.cpp
        mainwindow.cpp
        mainwindow.h
        mainwindow.ui
        # ===== 页面组件 =====
        page_home.cpp
        page_home.h
        page_home.ui
        page_import.cpp
        page_import.h
        page_import.ui
        page_words.cpp
        page_words.h
        page_review.cpp
        page_review.h
        page_review.ui
        page_stats.cpp
        page_stats.h
        page_stats.ui
        page_sentences.cpp
        page_sentences.h
        sentencemanager.cpp
        sentencemanager.h
        reviewdialog.cpp
        reviewdialog.h
        # ===== 公共服务 =====
        aiservice.cpp
        aiservice.h
        databasemanager.h
        databasemanager.cpp
        logindialog.cpp
        logindialog.h
        flowlayout.h
        flowlayout.cpp
        flashcard.h
        flashcard.cpp
        wordmanager.cpp
        wordmanager.h
        usermanager.cpp
        usermanager.h
        worddetaildialog.cpp
        worddetaildialog.h
        # ===== 测试功能 =====
        page_quiz.h
        page_quiz.cpp
        page_quiz.ui
        circularprogress.h
        circularprogress.cpp
        # ===== 单词筛选 =====
        page_tagfilter.h
        page_tagfilter.cpp
        # ===== 艾宾浩斯 + AI 语法测试题 =====
        page_ebbinghaus.h
        page_ebbinghaus.cpp
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(xiaoxueqi791
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
        100.json
        long_sentences.json
        resources.qrc
    )
else()
    if(ANDROID)
        add_library(xiaoxueqi791 SHARED
            ${PROJECT_SOURCES}
        )
    else()
        add_executable(xiaoxueqi791
            ${PROJECT_SOURCES}
        )
    endif()
endif()

target_link_libraries(xiaoxueqi791 PRIVATE Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Sql Qt${QT_VERSION_MAJOR}::Network Qt${QT_VERSION_MAJOR}::PrintSupport Qt${QT_VERSION_MAJOR}::Charts)

file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/100.json DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/long_sentences.json DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/word_banks DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.xiaoxueqi791)
endif()
set_target_properties(xiaoxueqi791 PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS xiaoxueqi791
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(xiaoxueqi791)
endif()
