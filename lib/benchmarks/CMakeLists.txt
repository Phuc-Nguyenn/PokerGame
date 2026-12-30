find_package(benchmark REQUIRED)

add_executable(evaluator_benchmarks
	BenchmarkEvaluator.cpp
	${POKER_EVALUATOR_SOURCES}
	${CMAKE_CURRENT_SOURCE_DIR}/../src/Card.cpp
)

add_dependencies(evaluator_benchmarks generate_lut_hash_tables)

target_include_directories(evaluator_benchmarks PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/../3rdparty
	${CMAKE_CURRENT_SOURCE_DIR}/../include
	${CMAKE_CURRENT_SOURCE_DIR}/../include/Evaluator
	${LUT_HASH_GENERATED_DIR}
	$<TARGET_PROPERTY:Tracy::TracyClient,INTERFACE_INCLUDE_DIRECTORIES>
)

target_link_libraries(evaluator_benchmarks PRIVATE
	benchmark::benchmark
	benchmark::benchmark_main
)
