cmake_minimum_required(VERSION 3.25)
project(monopolysim LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(engine STATIC src/game.cpp src/trade.cpp)
target_compile_options(engine PRIVATE -Wall -Wextra)
target_link_libraries(engine PUBLIC Threads::Threads)

add_executable(monopolysim src/main.cpp)
target_link_libraries(monopolysim PRIVATE engine)

enable_testing()
add_executable(check src/check.cpp)
target_link_libraries(check PRIVATE engine)
foreach(part RANGE 3)
  add_test(NAME books-${part} COMMAND check books ${part})
  add_test(NAME settled-${part} COMMAND check settled ${part})
endforeach()
foreach(part RANGE 9) # five markets, each with and without anticipation
  add_test(NAME trades-${part} COMMAND check trades ${part})
endforeach()
add_test(NAME dice COMMAND check dice)
