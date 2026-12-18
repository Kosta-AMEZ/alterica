cmake_minimum_required(VERSION 3.20)
project(Alterica VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Link the C/C++ runtime statically on Windows so the exe needs no extra installs
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)
set(FETCHCONTENT_QUIET ON)

# ---- raylib: window, drawing, input, audio ----
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(CUSTOMIZE_BUILD ON CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_MP3 ON CACHE BOOL "" FORCE)
FetchContent_Declare(raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG 5.5
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(raylib)

# ---- Dear ImGui: windows, ledgers and menus ----
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG v1.92.9b
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(imgui)

# ---- rlImGui: draws ImGui with raylib ----
FetchContent_Declare(rlimgui
  GIT_REPOSITORY https://github.com/raylib-extras/rlImGui.git
  GIT_TAG 5c17e70e98ae9f50ca94bdcad0e3b3536b46a203)
FetchContent_MakeAvailable(rlimgui)

add_library(imgui_lib STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${rlimgui_SOURCE_DIR}/rlImGui.cpp)
target_include_directories(imgui_lib PUBLIC ${imgui_SOURCE_DIR} ${rlimgui_SOURCE_DIR})
target_compile_definitions(imgui_lib PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS NO_FONT_AWESOME)
target_link_libraries(imgui_lib PUBLIC raylib)

file(GLOB GAME_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
set(APP_SOURCES ${GAME_SOURCES})
if(WIN32)
  list(APPEND APP_SOURCES ${CMAKE_SOURCE_DIR}/res/alterica.rc)
endif()
add_executable(Alterica ${APP_SOURCES})
target_link_libraries(Alterica PRIVATE raylib imgui_lib)
target_compile_definitions(Alterica PRIVATE ALTERICA_VERSION="${PROJECT_VERSION}")

if(WIN32)
  target_link_libraries(Alterica PRIVATE dbghelp)
  # a windowed app: no console window behind the game
  if(MSVC)
    # keep symbols in a separate .pdb so crash reports name the function
    target_compile_options(Alterica PRIVATE /Zi)
    target_link_options(Alterica PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /DEBUG /OPT:REF /OPT:ICF)
  else()
    target_link_options(Alterica PRIVATE -mwindows -static -static-libgcc -static-libstdc++ -s)
  endif()
endif()

# Put the game data next to the exe so it runs straight from the build folder
add_custom_command(TARGET Alterica POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE_DIR:Alterica>/data
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/../assets/music $<TARGET_FILE_DIR:Alterica>/data/music)

# A small headless check of the simulation (no window): runs a few game years
add_executable(simtest ${GAME_SOURCES})
target_link_libraries(simtest PRIVATE raylib imgui_lib)
target_compile_definitions(simtest PRIVATE ALTERICA_SIMTEST ALTERICA_VERSION="${PROJECT_VERSION}")
set_target_properties(simtest PROPERTIES EXCLUDE_FROM_ALL TRUE)
