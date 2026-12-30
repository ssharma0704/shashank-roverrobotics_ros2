cmake_minimum_required(VERSION 3.20)
project(roverrobotics_driver)

# rclcpp on Lyrical needs C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-g)
endif()

find_package(ament_cmake REQUIRED)
find_package(Eigen3 REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
#find_package(rover_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(nav_msgs REQUIRED)
find_package(rcpputils REQUIRED)
find_package(tf2 REQUIRED)
find_package(tf2_ros REQUIRED)
find_package(tf2_geometry_msgs REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(diagnostic_msgs REQUIRED)
find_package(std_srvs REQUIRED)
#find_package(diagnostic_updater REQUIRED)

#include_directories(include/)
#file(GLOB_RECURSE AllHeaders ${PROJECT_SOURCE_DIR}/*.hpp)

#add_library(librover SHARED IMPORTED)
#set_target_properties(librover PROPERTIES
#  IMPORTED_LOCATION "/usr/lib/liblibrover.so"
#  INTERFACE_INCLUDE_DIRECTORIES "/usr/include/librover")




add_executable(roverrobotics_driver
  src/roverrobotics_ros2_driver.cpp
  library/librover/src/protocol_pro.cpp
  library/librover/src/comm_serial.cpp
  library/librover/src/utils.cpp
  library/librover/src/comm_can.cpp
  library/librover/src/control.cpp
  library/librover/src/vesc.cpp
  library/librover/src/vesc_uart.cpp
  library/librover/src/utilities.cpp
  library/librover/src/protocol_zero_2.cpp
  library/librover/src/differential_robot.cpp)

#target_link_libraries(roverrobotics_driver librover)



target_include_directories(roverrobotics_driver
  PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/library/librover/include>
  $<INSTALL_INTERFACE:include>)

# ament_target_dependencies() was removed in Lyrical
target_link_libraries(roverrobotics_driver PUBLIC
  Eigen3::Eigen
  rclcpp::rclcpp
  rcpputils::rcpputils
  tf2::tf2
  tf2_ros::tf2_ros
  tf2_geometry_msgs::tf2_geometry_msgs
  ${std_msgs_TARGETS}
  ${geometry_msgs_TARGETS}
  ${nav_msgs_TARGETS}
  ${sensor_msgs_TARGETS}
  ${diagnostic_msgs_TARGETS}
  ${std_srvs_TARGETS})

install(DIRECTORY
  launch
  config
  maps
  DESTINATION share/${PROJECT_NAME})

# These moved into subfolders. A build over an older one would leave the old copies behind,
# and ros2 launch refuses a file name that it finds twice
install(CODE "
  foreach(name accessories.launch.py navigation_launch.py nav2_backend.py ps4_controller.launch.py
      ps5_controller.launch.py robot_localizer.launch.py slam_launch.py)
    file(REMOVE \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/share/${PROJECT_NAME}/launch/\${name}\")
  endforeach()")

install(TARGETS
  roverrobotics_driver
  DESTINATION lib/${PROJECT_NAME})

# one-screen /diagnostics summary: ros2 run roverrobotics_driver rover_pro_doctor
install(PROGRAMS
  scripts/rover_pro_doctor
  DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  find_package(ament_cmake_pytest REQUIRED)

  ament_add_gtest(test_librover
    test/test_kinematics.cpp
    test/test_pid.cpp
    test/test_motion_control.cpp
    test/test_vesc.cpp
    library/librover/src/control.cpp
    library/librover/src/vesc.cpp
    TIMEOUT 120)
  target_include_directories(test_librover PRIVATE library/librover/include)
  target_compile_definitions(test_librover PRIVATE CONFIG_DIR="${CMAKE_CURRENT_SOURCE_DIR}/config")

  ament_add_pytest_test(test_configs test/test_configs.py
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

  # VESC serial framing, and Zero 2 against a fake VESC pair on a pty
  ament_add_gtest(test_vesc_uart
    test/test_vesc_uart.cpp
    library/librover/src/vesc_uart.cpp
    library/librover/src/protocol_zero_2.cpp
    library/librover/src/control.cpp
    library/librover/src/comm_serial.cpp
    library/librover/src/comm_can.cpp
    library/librover/src/utilities.cpp
    library/librover/src/utils.cpp
    TIMEOUT 120)
  target_include_directories(test_vesc_uart PRIVATE library/librover/include)
  target_link_libraries(test_vesc_uart util)

  # Rover Pro reply parser, plus the protocol against a fake board on a pty
  ament_add_gtest(test_protocol_pro
    test/test_protocol_pro.cpp
    library/librover/src/protocol_pro.cpp
    library/librover/src/comm_serial.cpp
    library/librover/src/utils.cpp
    TIMEOUT 900)  # ~400 s on a CI runner: the fake-board pty tests run in real time
  target_include_directories(test_protocol_pro PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/library/librover/include)
  # Rover Pro /diagnostics: one fault-injection test per catalogue row
  ament_add_gtest(test_pro_diagnostics
    test/test_pro_diagnostics.cpp
    library/librover/src/protocol_pro.cpp
    library/librover/src/comm_serial.cpp
    library/librover/src/utils.cpp
    TIMEOUT 120)
  target_include_directories(test_pro_diagnostics PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/library/librover/include)
  set_source_files_properties(test/test_pro_diagnostics.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")
  # rover_pro_doctor formatting, offline
  ament_add_pytest_test(test_rover_pro_doctor test/test_rover_pro_doctor.py TIMEOUT 60
    ENV PYTHONDONTWRITEBYTECODE=1)
endif()

ament_package()
