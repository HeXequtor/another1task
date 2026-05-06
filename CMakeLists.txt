cmake_minimum_required(VERSION 3.16)
project(TestQuest LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(testquest_common
  src/common/Packet.cpp
  src/common/Limits.cpp
)

target_include_directories(testquest_common PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_SOURCE_DIR}/src/common
)

add_executable(testquest_client
  src/client/main.cpp
)
target_link_libraries(testquest_client PRIVATE testquest_common)

add_executable(testquest_server
  src/server/main.cpp
)
target_link_libraries(testquest_server PRIVATE testquest_common)

find_package(Qt5 COMPONENTS Widgets Network QUIET)

if(Qt5_FOUND)
  set(CMAKE_AUTOMOC ON)
  set(CMAKE_AUTOUIC ON)
  set(CMAKE_AUTORCC ON)

  add_executable(testquest_gui_client
    src/gui_client/main.cpp
    src/gui_client/ClientWindow.h
    src/gui_client/ClientWindow.cpp
  )
  target_link_libraries(testquest_gui_client
    PRIVATE
      testquest_common
      Qt5::Widgets
      Qt5::Network
  )

  add_executable(testquest_gui_server
    src/gui_server/main.cpp
    src/gui_server/ServerWindow.h
    src/gui_server/ServerWindow.cpp
  )
  target_link_libraries(testquest_gui_server
    PRIVATE
      testquest_common
      Qt5::Widgets
      Qt5::Network
  )
else()
  message(STATUS "Qt5 (Widgets, Network) not found. GUI targets will not be built.")
endif()

