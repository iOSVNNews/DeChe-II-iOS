cmake_minimum_required(VERSION 3.21)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
  message(FATAL_ERROR "Use the Xcode generator with -DCMAKE_SYSTEM_NAME=iOS.")
endif()
project(DeCheIIMovement LANGUAGES CXX OBJCXX)
find_library(UIKIT UIKit REQUIRED)
find_library(QUARTZCORE QuartzCore REQUIRED)
find_library(COREGRAPHICS CoreGraphics REQUIRED)
find_library(UNIFORMTYPES UniformTypeIdentifiers REQUIRED)
add_executable(DeCheIIMovement MACOSX_BUNDLE main.mm ../src/sld_decode.cpp)
set_target_properties(DeCheIIMovement PROPERTIES
  CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES
  OBJCXX_STANDARD 17 OBJCXX_STANDARD_REQUIRED YES
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist"
  XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.iosvn.deche2.movementqa"
  XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2")
target_compile_options(DeCheIIMovement PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_include_directories(DeCheIIMovement PRIVATE ../src)
target_link_libraries(DeCheIIMovement PRIVATE ${UIKIT} ${QUARTZCORE} ${COREGRAPHICS} ${UNIFORMTYPES})
