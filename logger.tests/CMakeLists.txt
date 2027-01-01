# Una GoogleTest già installata, se c'è: mescolarne due non si collega.
find_package(GTest CONFIG QUIET)
if(NOT GTest_FOUND)
    include(FetchContent)

    FetchContent_Declare(
      googletest
      GIT_REPOSITORY https://github.com/google/googletest.git
      GIT_TAG        v1.14.0
    )

    # Costringe GoogleTest a compilarsi dinamicamente (MD/MDd) come il resto del nostro progetto
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

    FetchContent_MakeAvailable(googletest)
endif()

add_executable(logger_tests test_main.cpp)

target_link_libraries(logger_tests PRIVATE 
    logger 
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(logger_tests)

if(TARGET logger_net)
    find_package(glaze CONFIG REQUIRED)
    find_package(asio CONFIG REQUIRED)
    add_executable(logger_net_tests net_test.cpp)
    target_link_libraries(logger_net_tests PRIVATE logger_net glaze::glaze asio::asio GTest::gtest_main)
    if(MSVC)
        target_compile_options(logger_net_tests PRIVATE /utf-8 /Zc:__cplusplus /bigobj)
        target_compile_definitions(logger_net_tests PRIVATE _WIN32_WINNT=0x0A00)
    endif()
    gtest_discover_tests(logger_net_tests)
endif()