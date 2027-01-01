# glaze e asio: quelli del progetto che ci contiene, se ci sono; altrimenti un pacchetto installato.
if(NOT TARGET glaze::glaze)
    find_package(glaze CONFIG REQUIRED)
endif()
if(NOT TARGET asio::asio)
    find_package(asio CONFIG REQUIRED)
endif()
find_package(Threads REQUIRED)

add_library(logger_net STATIC src/WebSocketSink.cpp)
add_library(logger::net ALIAS logger_net)

target_compile_features(logger_net PUBLIC cxx_std_23)
target_include_directories(logger_net PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
# Privati: chi usa il sink non vede la libreria di rete.
target_link_libraries(logger_net PUBLIC logger PRIVATE glaze::glaze asio::asio Threads::Threads)

if(MSVC)
    target_compile_options(logger_net PRIVATE /utf-8 /Zc:__cplusplus /bigobj)
    target_compile_definitions(logger_net PRIVATE _WIN32_WINNT=0x0A00)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # Falso allarme di GCC 13 in glaze.
    target_compile_options(logger_net PRIVATE -Wno-stringop-overflow)
    if(CMAKE_CXX_FLAGS MATCHES "-fsanitize=thread")
        target_compile_options(logger_net PRIVATE -Wno-tsan) # atomic_thread_fence di asio
    endif()
endif()
