cmake_minimum_required(VERSION 3.20)
project(TavrynexoArchive LANGUAGES CXX)
if(NOT WIN32)
  message(FATAL_ERROR "Tavrynexo Archive is a native Windows application. Build it on Windows (MSVC).")
endif()
enable_language(RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")      # static CRT: the exe runs on any Windows PC, no redistributable needed

# Every .cpp in src/ is compiled automatically; fail early with a clear message if the upload is incomplete.
file(GLOB TVX_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
foreach(f main.cpp zipcore.cpp crypto.cpp lzma.cpp tar.cpp sevenzip.cpp app.rc resource.h i18n.hpp dialogs.hpp winutil.hpp lzma.hpp crypto.hpp zipcore.hpp app.manifest)
  if(NOT EXISTS ${CMAKE_SOURCE_DIR}/src/${f})
    message(FATAL_ERROR "Missing file src/${f} - upload the COMPLETE contents of the zip (all of src/, assets/, tests/, CMakeLists.txt, .github/).")
  endif()
endforeach()
foreach(f app.ico archive.ico toolbar32.bmp toolbar48.bmp)
  if(NOT EXISTS ${CMAKE_SOURCE_DIR}/assets/${f})
    message(FATAL_ERROR "Missing file assets/${f} - upload the complete assets/ folder.")
  endif()
endforeach()
message(STATUS "Sources: ${TVX_SOURCES}")

add_executable(TavrynexoArchive WIN32 ${TVX_SOURCES} src/app.rc)

target_compile_definitions(TavrynexoArchive PRIVATE UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
target_include_directories(TavrynexoArchive PRIVATE src)
target_compile_options(TavrynexoArchive PRIVATE /utf-8 /W3 /permissive- /EHsc /O2 /GL)
target_link_options(TavrynexoArchive PRIVATE /MANIFEST:NO /LTCG /OPT:REF /OPT:ICF)
target_link_libraries(TavrynexoArchive PRIVATE comctl32 shell32 shlwapi ole32 comdlg32 uxtheme user32 gdi32 advapi32 uuid)
set_target_properties(TavrynexoArchive PROPERTIES OUTPUT_NAME "TavrynexoArchive")
