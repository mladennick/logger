include(FetchContent)

FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG        v1.14.0
)

# Costringe GoogleTest a compilarsi dinamicamente (MD/MDd) come il resto del nostro progetto
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googletest)

add_executable(logger_tests test_main.cpp)

target_link_libraries(logger_tests PRIVATE 
    logger 
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(logger_tests)