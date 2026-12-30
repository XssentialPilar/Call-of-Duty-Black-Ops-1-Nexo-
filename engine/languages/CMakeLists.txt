cmake_minimum_required(VERSION 3.23)
project(NexoLanguages LANGUAGES C CXX)
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "The NEXO BO1 language provider is Win32")
endif()
if(NOT EXISTS "${T5_SOURCE}/win32/bo1_locale_api.h" OR NOT EXISTS "${CMAKE_BINARY_DIR}/bo1_text_manifest.h")
    message(FATAL_ERROR "Prepare the NEXO source and compile_text.py first")
endif()
set(ZLIB "${T5_SOURCE}/zlib")
add_library(NexoLanguages SHARED provider.cpp content_digests.h content_ff.inl content_ff_digests.h
    content_iwd.inl iwd_catalog.h voice_bank.inl localized_zone.inl retail.inl
    "${ZLIB}/adler32.c" "${ZLIB}/crc32.c" "${ZLIB}/inflate.c" "${ZLIB}/inftrees.c"
    "${ZLIB}/inffast.c" "${ZLIB}/zutil.c" "${ZLIB}/uncompr.c")
target_include_directories(NexoLanguages PRIVATE "${T5_SOURCE}" "${CMAKE_BINARY_DIR}")
target_compile_features(NexoLanguages PRIVATE cxx_std_20)
target_link_libraries(NexoLanguages PRIVATE bcrypt)
target_compile_definitions(NexoLanguages PRIVATE _WIN32_WINNT=0x0601 _CRT_SECURE_NO_WARNINGS)
set_target_properties(NexoLanguages PROPERTIES OUTPUT_NAME "BO1-Languages"
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/../bin")
if(MSVC)
    target_compile_options(NexoLanguages PRIVATE /utf-8 /guard:cf /GS /Gy /Brepro)
    target_link_options(NexoLanguages PRIVATE /DYNAMICBASE /NXCOMPAT /guard:cf /INCREMENTAL:NO /Brepro)
endif()

# QA only. Keep the provider's production dependency graph unmodified.
add_executable(LocaleProbe EXCLUDE_FROM_ALL locale_probe.cpp)
target_include_directories(LocaleProbe PRIVATE "${T5_SOURCE}")
target_compile_features(LocaleProbe PRIVATE cxx_std_20)
set_target_properties(LocaleProbe PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
