cmake_minimum_required(VERSION 3.16)
project(RobotArm3D LANGUAGES CXX)

add_library(robot_arm STATIC src/robot_arm.cpp)
target_include_directories(robot_arm PUBLIC include)
target_compile_features(robot_arm PUBLIC cxx_std_17)

find_package(OpenGL REQUIRED)
find_package(FreeGLUT CONFIG REQUIRED)
add_executable(robot_arm_demo src/robot_arm_demo.cpp)
target_link_libraries(robot_arm_demo PRIVATE robot_arm OpenGL::GL FreeGLUT::freeglut)

if(WIN32)
    target_link_libraries(robot_arm_demo PRIVATE gdi32)
    get_target_property(FREEGLUT_TYPE FreeGLUT::freeglut TYPE)
    if(FREEGLUT_TYPE STREQUAL "SHARED_LIBRARY")
        add_custom_command(TARGET robot_arm_demo POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:FreeGLUT::freeglut>" "$<TARGET_FILE_DIR:robot_arm_demo>"
            VERBATIM)
    endif()
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(robot_arm_check tests/robot_arm_check.cpp)
    target_link_libraries(robot_arm_check PRIVATE robot_arm)
    add_test(NAME robot_arm_check COMMAND robot_arm_check)
endif()
