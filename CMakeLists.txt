cmake_minimum_required(VERSION 3.28...3.30)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/common/bootstrap.cmake" NO_POLICY_SCOPE)

project(${_name} VERSION ${_version})

option(ENABLE_FRONTEND_API "Use obs-frontend-api for UI functionality" ON)

include(compilerconfig)
include(defaults)
include(helpers)

add_library(${CMAKE_PROJECT_NAME} MODULE)

find_package(libobs REQUIRED)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::libobs)

find_package(obs-frontend-api REQUIRED)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::obs-frontend-api)

# Qt (OBS's own, which OBS ships): only to take the Defaults button off OBSPETS sources' properties
# dialogs (src/dialog-tweaks.cpp), where one click would wipe a pet's settings. Resetting is on the
# settings page instead, behind typing the source's name.
# Qt Gui: Sintools Chat draws its messages with QPainter (src/sintools-chat/)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)

# HTTP and WebSockets (Twitch EventSub, Kick, the OBSPETS backend). OBS ships libcurl.
find_package(CURL REQUIRED)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE CURL::libcurl)

# Lua 5.4 (MIT), only to read character packs (pack.lua) as data.
file(GLOB LUA_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/deps/lua/src/*.c")
list(FILTER LUA_SOURCES EXCLUDE REGEX ".*/(lua|luac|onelua)\\.c$")
add_library(obspet-lua STATIC ${LUA_SOURCES})
target_include_directories(obspet-lua PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/deps/lua/src")
set_property(TARGET obspet-lua PROPERTY POSITION_INDEPENDENT_CODE ON)
target_compile_options(obspet-lua PRIVATE /W0 /wd4244 /wd4310)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE obspet-lua)

target_compile_features(${CMAKE_PROJECT_NAME} PRIVATE cxx_std_17)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE NOMINMAX)
# winhttp: Sintools Chat's chat sockets (src/sintools-chat/ws.cpp)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE ws2_32 shell32 crypt32 gdi32 ole32 bcrypt winhttp)

# Sintools Chat: the native chat source Sintools builds in too. src/sintools-chat/ is a copy of the
# stream-tools repo's obs-shared/sintools-chat/ (tools/sync-shared-chat.py there): change that one.
file(GLOB SINTOOLS_CHAT_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/sintools-chat/*.cpp")
set_source_files_properties(${SINTOOLS_CHAT_SOURCES} PROPERTIES COMPILE_DEFINITIONS WIN32_LEAN_AND_MEAN)

target_sources(
  ${CMAKE_PROJECT_NAME}
  PRIVATE
    src/plugin-main.cpp
    src/util.cpp
    src/audio.cpp
    src/pack.cpp
    src/net.cpp
    src/hub.cpp
    src/reward-plan.cpp
    src/reward-plan.hpp
    src/pet.cpp
    src/pet-render.cpp
    src/pet-source.cpp
    src/chat-server.cpp
    src/chat-source.cpp
    src/editor.cpp
    src/settings.cpp
    src/updater.cpp
    src/notice-card.cpp
    src/credit-notice.cpp
    src/dialog-tweaks.cpp
    ${SINTOOLS_CHAT_SOURCES}
)

set_target_properties_plugin(${CMAKE_PROJECT_NAME} PROPERTIES OUTPUT_NAME ${_name})

# tools/notice-preview.cpp: draws the credit notice cards to pictures (not part of the plugin)
add_executable(notice-preview EXCLUDE_FROM_ALL tools/notice-preview.cpp src/notice-card.cpp)
target_compile_features(notice-preview PRIVATE cxx_std_17)
target_compile_definitions(notice-preview PRIVATE NOMINMAX UNICODE _UNICODE)
target_link_libraries(notice-preview PRIVATE gdi32 user32)

# tools/wings-preview.cpp: draws src/wings.hpp's wing frames to pictures (not part of the plugin)
add_executable(wings-preview EXCLUDE_FROM_ALL tools/wings-preview.cpp)
target_compile_features(wings-preview PRIVATE cxx_std_17)
target_compile_definitions(wings-preview PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)

# tools/model3d-preview.cpp: draws src/model3d.hpp's 3D estimate of a frame to pictures (not part of the plugin)
add_executable(model3d-preview EXCLUDE_FROM_ALL tools/model3d-preview.cpp)
target_compile_features(model3d-preview PRIVATE cxx_std_17)
target_compile_definitions(model3d-preview PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)

