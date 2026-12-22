cmake_minimum_required(VERSION 3.14)
project(rest_c_server VERSION 1.0)

# ----------------------------------------------------------------------------
# Стандарт C++17 (нужен для inline-переменных и structured bindings)
# ----------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ----------------------------------------------------------------------------
# Собираем все .cpp и .hpp файлы проекта
# ----------------------------------------------------------------------------
file(GLOB_RECURSE SOURCES "main.cpp" "src/**/*.hpp" "src/**/*.cpp")
add_executable(rest_server ${SOURCES})

# ----------------------------------------------------------------------------
# Многопоточность (используется httplib.h)
# ----------------------------------------------------------------------------
find_package(Threads REQUIRED)
target_link_libraries(rest_server PRIVATE Threads::Threads)

# ----------------------------------------------------------------------------
# Платформенные зависимости
# ----------------------------------------------------------------------------
if(WIN32)
    # Windows: сокеты линкуются отдельно
    target_link_libraries(rest_server PRIVATE ws2_32)
else()
    # Linux / macOS: системная SQLite
    find_package(SQLite3 REQUIRED)
    target_link_libraries(rest_server PRIVATE SQLite::SQLite3)
endif()
if(MSVC)
    target_compile_options(rest_server PRIVATE /utf-8 /bigobj)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(test_variant_mine tests/test_variant_mine.cpp)
    foreach(i RANGE 1 48)
        add_test(NAME logistics_${i} COMMAND test_variant_mine ${i})
    endforeach()
endif()

add_executable(logistics console/logistics.cpp)
if(BUILD_TESTING)
    add_executable(test_series tests/test_series.cpp)
    foreach(i RANGE 1 36)
        add_test(NAME comparison_${i} COMMAND test_series ${i})
    endforeach()
    add_test(NAME console_example COMMAND logistics
        "${CMAKE_CURRENT_SOURCE_DIR}/examples/periods.json" --json)
    set_tests_properties(console_example PROPERTIES
        PASS_REGULAR_EXPRESSION "best_period\":3")
endif()
