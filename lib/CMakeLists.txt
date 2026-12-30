set(JSON_BuildTests OFF CACHE INTERNAL "")

find_package(Boost REQUIRED)
find_package(fmt REQUIRED)
find_package(spdlog REQUIRED)
find_package(nlohmann_json 3.12.0 REQUIRED)
find_package(Tracy REQUIRED)

enable_testing()

set(POKER_EVALUATOR_SOURCES
	${CMAKE_CURRENT_SOURCE_DIR}/src/Evaluator/EvaluatorDpHash.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/Evaluator/EvaluatorLutHash.cpp
)

set(LUT_HASH_GENERATED_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
set(LUT_HASH_GENERATED_HEADER ${LUT_HASH_GENERATED_DIR}/EvaluatorLutHashTables.hpp)

add_executable(gen_evaluator_lut_hash_tables
	src/Evaluator/GenEvaluatorLutHashTables.cpp
)

target_include_directories(gen_evaluator_lut_hash_tables PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/3rdparty
	${CMAKE_CURRENT_SOURCE_DIR}/include
	${CMAKE_CURRENT_SOURCE_DIR}/include/Evaluator
)

add_custom_command(
	OUTPUT ${LUT_HASH_GENERATED_HEADER}
	COMMAND ${CMAKE_COMMAND} -E make_directory ${LUT_HASH_GENERATED_DIR}
	COMMAND gen_evaluator_lut_hash_tables ${LUT_HASH_GENERATED_HEADER}
	DEPENDS gen_evaluator_lut_hash_tables
	COMMENT "Generating EvaluatorLutHash perfect hash tables"
)

add_custom_target(generate_lut_hash_tables DEPENDS ${LUT_HASH_GENERATED_HEADER})

add_library(PokerSimLib STATIC 
	src/Card.cpp
	src/Common.cpp
	src/Connection.cpp
	src/Deck.cpp
	${POKER_EVALUATOR_SOURCES}
	src/Player/PlayerBase.cpp
	src/Player/HttpPlayer.cpp
	src/Player/PlayerStub.cpp
	src/PokerGame.cpp
	src/Serializer.cpp
	errors/Error.cpp
)

add_dependencies(PokerSimLib generate_lut_hash_tables)

target_include_directories(PokerSimLib PUBLIC 
${CMAKE_CURRENT_SOURCE_DIR}/3rdparty
${CMAKE_CURRENT_SOURCE_DIR}/include
${CMAKE_CURRENT_SOURCE_DIR}/include/Evaluator
${CMAKE_CURRENT_SOURCE_DIR}/include/Player
${CMAKE_CURRENT_SOURCE_DIR}/include/Player/detail
${CMAKE_CURRENT_SOURCE_DIR}/errors
)

target_include_directories(PokerSimLib PRIVATE
${LUT_HASH_GENERATED_DIR}
)

target_link_libraries(PokerSimLib PUBLIC
Boost::boost
Boost::filesystem 
Boost::system
spdlog::spdlog
fmt::fmt
nlohmann_json::nlohmann_json
Tracy::TracyClient
)

target_compile_definitions(PokerSimLib PRIVATE
    $<$<CONFIG:Debug>:SPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_TRACE>
)

add_subdirectory(unit_tests)
add_subdirectory(benchmarks)