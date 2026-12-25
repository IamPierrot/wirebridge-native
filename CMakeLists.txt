cmake_minimum_required(VERSION 3.21)
project(wirebridge VERSION 1.0.0 LANGUAGES C)

include(GNUInstallDirs)
include(CTest)
find_package(PkgConfig REQUIRED)
pkg_check_modules(WIRESHARK REQUIRED IMPORTED_TARGET wireshark)
set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)

add_library(wirebridge SHARED
    src/child.c src/fields.c src/packet.c src/prefs.c src/registry.c
    src/tree.c src/validate.c src/values.c)
target_include_directories(wirebridge PUBLIC include)
target_link_libraries(wirebridge PRIVATE PkgConfig::WIRESHARK)
target_link_options(wirebridge PRIVATE -Wl,-z,defs)
set_target_properties(wirebridge PROPERTIES VERSION ${PROJECT_VERSION} SOVERSION ${PROJECT_VERSION_MAJOR})

file(RELATIVE_PATH PC_PREFIX "${CMAKE_INSTALL_FULL_LIBDIR}/pkgconfig" "${CMAKE_INSTALL_PREFIX}")
configure_file(cmake/wirebridge.pc.in wirebridge.pc @ONLY)
install(TARGETS wirebridge LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/wirebridge DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/wirebridge.pc DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/wirebridge)

if(BUILD_TESTING)
    add_executable(validate tests/validate.c)
    target_compile_options(validate PRIVATE -UNDEBUG)
    target_link_libraries(validate PRIVATE wirebridge)
    add_test(NAME validate COMMAND validate)

    add_library(sample MODULE tests/sample.c)
    target_link_libraries(sample PRIVATE wirebridge PkgConfig::WIRESHARK)
    set_target_properties(sample PROPERTIES PREFIX "")
    add_test(NAME dissect COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/dissect.sh $<TARGET_FILE:sample>)
endif()
