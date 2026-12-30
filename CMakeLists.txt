cmake_minimum_required(VERSION 3.16)
project(tanah_para_arwah CXX C)
set(CMAKE_CXX_STANDARD 14)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(SDL2 REQUIRED)
add_executable(tpa src/main.cpp)
target_include_directories(tpa PRIVATE ${SDL2_INCLUDE_DIRS})
if(TARGET SDL2::SDL2-static AND VITA)
  target_link_libraries(tpa SDL2::SDL2-static)
elseif(TARGET SDL2::SDL2)
  target_link_libraries(tpa SDL2::SDL2)
else()
  target_link_libraries(tpa ${SDL2_LIBRARIES})
endif()

if(VITA)
  include("${VITASDK}/share/vita.cmake" REQUIRED)
  target_link_libraries(tpa ScePower_stub)
  vita_create_self(eboot.bin tpa)
  vita_create_vpk(tanah-para-arwah.vpk TPAR00001 eboot.bin
    VERSION "01.00"
    NAME "Tanah Para Arwah"
    FILE sce_sys/icon0.png sce_sys/icon0.png
    FILE assets assets)
endif()
