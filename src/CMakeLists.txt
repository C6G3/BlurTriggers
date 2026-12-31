# Everything but the plugin's start, so that the tests can use it too.
add_library(blur_triggers STATIC
    AddOn.cpp
    Car.cpp
    Clip.cpp
    Drawings.cpp
    Game.cpp
    GameCheck.cpp
    Guard.cpp
    Input.cpp
    Keys.cpp
    Log.cpp
    Painter.cpp
    Parts.cpp
    Scripts.cpp
    Settings.cpp
    Shared.cpp
    Sounds.cpp
    Together.cpp
    Triggers.cpp)
target_link_libraries(blur_triggers PUBLIC project_options minhook user32 gdi32 dsound)

add_library(BlurTriggers MODULE Plugin.cpp plugin.rc)
target_link_libraries(BlurTriggers PRIVATE blur_triggers)
configure_file(version.h.in version.h @ONLY)
target_include_directories(BlurTriggers PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
# The settings, the sounds and the licences are a part of the resource file: build it again when they change.
file(GLOB sounds CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/sounds/*.wav")
file(GLOB licences CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/LICENSE" "${PROJECT_SOURCE_DIR}/third_party/*/LICENSE.txt")
set_source_files_properties(plugin.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/BlurTriggers.ini;${sounds};${licences}")
set_target_properties(BlurTriggers PROPERTIES SUFFIX ".asi")
