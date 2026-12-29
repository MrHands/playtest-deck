target_sources(
    deck-core
    PRIVATE
    projectstore.hpp
    projectstore.cpp
    sessionstore.hpp
    sessionstore.cpp
    gitmetadataprovider.hpp
    gitmetadataprovider.cpp
    sessionreader.hpp
    sessionreader.cpp
    reportexporter.hpp
    reportexporter.cpp
)
target_include_directories(deck-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
