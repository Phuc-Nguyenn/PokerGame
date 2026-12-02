set(JSON_BuildTests OFF CACHE INTERNAL "")

find_package(Boost REQUIRED)
find_package(fmt REQUIRED)
find_package(spdlog REQUIRED)
find_package(nlohmann_json 3.12.0 REQUIRED)
find_package(Tracy REQUIRED)

enable_testing()

add_library(PokerSimLib STATIC 
	src/Card.cpp
	src/Common.cpp
	src/Connection.cpp
	src/Deck.cpp
	src/Evaluator/Evaluator.cpp
	src/Player/PlayerBase.cpp
	src/Player/HttpPlayer.cpp
	src/Player/PlayerStub.cpp
	src/PokerGame.cpp
	src/Serializer.cpp
	errors/Error.cpp
)

target_include_directories(PokerSimLib PUBLIC 
${CMAKE_CURRENT_SOURCE_DIR}/3rdparty
${CMAKE_CURRENT_SOURCE_DIR}/include
${CMAKE_CURRENT_SOURCE_DIR}/include/Evaluator
${CMAKE_CURRENT_SOURCE_DIR}/include/Player
${CMAKE_CURRENT_SOURCE_DIR}/include/Player/detail
${CMAKE_CURRENT_SOURCE_DIR}/errors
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