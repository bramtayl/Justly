# what every suite shares, compiled once
qt_add_library(JustlyTestFixture STATIC
    "TestFixture.cpp"
    "TestFixture.hpp"
    "test_helpers.cpp"
    "test_helpers.hpp"
)
target_include_directories(JustlyTestFixture PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
)
target_link_libraries(JustlyTestFixture PUBLIC
    JustlyLibrary
    Qt6::Test
)
