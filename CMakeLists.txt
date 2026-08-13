cmake_minimum_required(VERSION 4.3)
project(Acsii_converter)

include(FetchContent)

FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz)
FetchContent_MakeAvailable(json)

find_package( OpenCV REQUIRED )
include_directories( ${OpenCV_INCLUDE_DIRS} )

set(CMAKE_CXX_STANDARD 20)

add_executable(Acsii_converter main.cpp)
target_link_libraries(Acsii_converter PRIVATE ${OpenCV_LIBS} )
target_link_libraries(Acsii_converter PRIVATE nlohmann_json::nlohmann_json)