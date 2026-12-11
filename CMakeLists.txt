cmake_minimum_required(VERSION 3.22)
project(sweatch_core VERSION 0.4.0 LANGUAGES CXX)
if(ANDROID)
 set(SWEATCH_TESTS_DEFAULT OFF)
else()
 set(SWEATCH_TESTS_DEFAULT ON)
endif()
option(SWEATCH_BUILD_TESTS "Build native unit tests" ${SWEATCH_TESTS_DEFAULT})
option(SWEATCH_ENABLE_SANITIZERS "Enable address and undefined behavior sanitizers" OFF)
add_library(sweatch_core STATIC
 core/src/cpu/interpreter.cpp
 core/src/memory/memory_bus.cpp
 core/src/memory/aarch64_mmu.cpp
 core/src/loader/nro_image.cpp
 core/src/loader/pfs0_archive.cpp
 core/src/loader/nso_image.cpp
 core/src/loader/nca_header.cpp
 core/src/loader/nca_header_crypto.cpp
 core/src/loader/nca_key_area.cpp
 core/src/loader/nca_section_crypto.cpp
 core/src/loader/nca_section_reader.cpp
 core/src/loader/key_file.cpp
 core/src/loader/key_store.cpp
 core/src/runtime/runtime.cpp
 core/src/bridge/dispatcher.cpp
 core/src/soc/virtual_soc.cpp)
target_include_directories(sweatch_core PUBLIC core/include)
target_compile_features(sweatch_core PUBLIC cxx_std_20)
target_compile_options(sweatch_core PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall;-Wextra;-Wpedantic;-Wconversion;-Wsign-conversion>)
if(SWEATCH_ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
 target_compile_options(sweatch_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
 target_link_options(sweatch_core PUBLIC -fsanitize=address,undefined)
endif()
if(SWEATCH_BUILD_TESTS)
 enable_testing()
 add_executable(sweatch_tests tests/test_main.cpp)
 target_link_libraries(sweatch_tests PRIVATE sweatch_core)
 add_test(NAME sweatch_tests COMMAND sweatch_tests)
 add_executable(sweatch_mmu_tests tests/test_mmu.cpp)
 target_link_libraries(sweatch_mmu_tests PRIVATE sweatch_core)
 add_test(NAME sweatch_mmu_tests COMMAND sweatch_mmu_tests)
 add_executable(sweatch_nro_tests tests/test_nro.cpp)
 target_link_libraries(sweatch_nro_tests PRIVATE sweatch_core)
 add_test(NAME sweatch_nro_tests COMMAND sweatch_nro_tests)
 add_executable(sweatch_pfs0_tests tests/test_pfs0.cpp)
 target_link_libraries(sweatch_pfs0_tests PRIVATE sweatch_core)
 add_test(NAME sweatch_pfs0_tests COMMAND sweatch_pfs0_tests)
 add_executable(sweatch_nso_tests tests/test_nso.cpp)
 target_link_libraries(sweatch_nso_tests PRIVATE sweatch_core)
 add_test(NAME sweatch_nso_tests COMMAND sweatch_nso_tests)
 add_executable(sweatch_nca_tests tests/test_nca.cpp)
 target_link_libraries(sweatch_nca_tests PRIVATE sweatch_core)
 add_test(NAME sweatch_nca_tests COMMAND sweatch_nca_tests)
 add_executable(sweatch_nca_crypto_tests tests/test_nca_crypto.cpp)
 target_link_libraries(sweatch_nca_crypto_tests PRIVATE sweatch_core)
 add_test(NAME sweatch_nca_crypto_tests COMMAND sweatch_nca_crypto_tests)
 find_package(OpenSSL QUIET COMPONENTS Crypto)
 if(OpenSSL_FOUND)
  add_executable(sweatch_nca_crypto_openssl_tests tests/test_nca_crypto_openssl.cpp)
  target_link_libraries(sweatch_nca_crypto_openssl_tests PRIVATE sweatch_core OpenSSL::Crypto)
  add_test(NAME sweatch_nca_crypto_openssl_tests COMMAND sweatch_nca_crypto_openssl_tests)
 endif()
 add_executable(sweatch_nca_section_reader_tests tests/test_nca_section_reader.cpp)
 target_link_libraries(sweatch_nca_section_reader_tests PRIVATE sweatch_core)
 add_test(NAME sweatch_nca_section_reader_tests COMMAND sweatch_nca_section_reader_tests)
 add_executable(sweatch_key_file_tests tests/test_key_file.cpp)
 target_link_libraries(sweatch_key_file_tests PRIVATE sweatch_core)
 add_test(NAME sweatch_key_file_tests COMMAND sweatch_key_file_tests)
 add_executable(sweatch_key_store_tests tests/test_key_store.cpp)
 target_link_libraries(sweatch_key_store_tests PRIVATE sweatch_core)
 add_test(NAME sweatch_key_store_tests COMMAND sweatch_key_store_tests)
 add_executable(sweatch_bridge_tests tests/test_bridge.cpp)
 target_link_libraries(sweatch_bridge_tests PRIVATE sweatch_core)
 add_test(NAME sweatch_bridge_tests COMMAND sweatch_bridge_tests)
endif()
if(ANDROID)
 add_library(sweatch_jni SHARED app/src/main/cpp/native_bridge.cpp app/src/main/cpp/vulkan_probe.cpp app/src/main/cpp/vulkan_diagnostics.cpp)
 target_link_libraries(sweatch_jni PRIVATE sweatch_core vulkan)
 target_compile_features(sweatch_jni PRIVATE cxx_std_20)
endif()
