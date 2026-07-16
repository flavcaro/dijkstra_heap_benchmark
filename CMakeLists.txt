cmake_minimum_required(VERSION 3.15)
project(dijkstra_heap_benchmark CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build ottimizzata di default (fondamentale per un benchmark: senza -O2
# i tempi misurati non sono realistici e i test diventano molto piu lenti)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O2")

# Tutti gli header sotto src/graph e src/dijkstra si includono come
# "graph/xxx.hpp" e "dijkstra/xxx.hpp"
include_directories(${CMAKE_SOURCE_DIR}/src)

# ---------------------------------------------------------------------------
# Eseguibile principale: genera i grafi, esegue Dijkstra con le 3 code di
# priorita e scrive results/benchmark_results.csv
# ---------------------------------------------------------------------------
add_executable(benchmark src/benchmark.cpp)

# ---------------------------------------------------------------------------
# Test specifici, uno per struttura dati / confronto, ciascuno un eseguibile
# indipendente (tests/)
# ---------------------------------------------------------------------------
add_executable(test_dary tests/test_dary.cpp)
add_executable(test_pairing tests/test_pairing.cpp)
add_executable(test_heap_pilot tests/test_heap_pilot.cpp)

enable_testing()
add_test(NAME test_dary COMMAND test_dary)
add_test(NAME test_pairing COMMAND test_pairing)
add_test(NAME test_heap_pilot COMMAND test_heap_pilot)
