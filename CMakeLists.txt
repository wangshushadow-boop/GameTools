cmake_minimum_required(VERSION 3.20)
project(GameTools LANGUAGES CXX)

add_library(GameTools STATIC modules/inventory/src/transfer.cpp)
add_library(GameTools::GameTools ALIAS GameTools)
target_compile_features(GameTools PUBLIC cxx_std_17)
target_include_directories(GameTools PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/modules/inventory/include>"
    "$<INSTALL_INTERFACE:include>")
set_target_properties(GameTools PROPERTIES POSITION_INDEPENDENT_CODE ON)

install(TARGETS GameTools ARCHIVE DESTINATION lib)
install(DIRECTORY modules/inventory/include/ DESTINATION include)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(tests)
    endif()
endif()
