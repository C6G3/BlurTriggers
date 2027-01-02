# Doesn't need Blur: parts, triggers, pointer, settings and sounds.
add_executable(triggers_test TriggersMain.cpp)
target_link_libraries(triggers_test PRIVATE blur_triggers)
add_test(NAME triggers COMMAND triggers_test)
# The settings and the sounds as they are at first, and a clip: a roof that lifts itself and slides back.
target_compile_definitions(triggers_test PRIVATE
    FIRST_SETTINGS="${PROJECT_SOURCE_DIR}/src/BlurTriggers.json"
    CLIP="${CMAKE_CURRENT_SOURCE_DIR}/roof.cycle"
    SOUNDS="${PROJECT_SOURCE_DIR}/sounds"
    ADDONS="$<TARGET_FILE:fake_BlurAddOns>")
# Another plugin that this one asks for the files of add-ons.
add_library(fake_BlurAddOns MODULE FakeAddOns.cpp)
target_link_libraries(fake_BlurAddOns PRIVATE project_options)
set_target_properties(fake_BlurAddOns PROPERTIES OUTPUT_NAME BlurAddOns SUFFIX .asi)
add_dependencies(triggers_test fake_BlurAddOns)

# Draws bubbles, points and the pointer into pictures, to look at them: drawings_test [folder]
add_executable(drawings_test DrawingsMain.cpp)
target_link_libraries(drawings_test PRIVATE blur_triggers)

# The same with whole bubbles, by Direct3D 9: painter_test [folder]
add_executable(painter_test PainterMain.cpp)
target_link_libraries(painter_test PRIVATE blur_triggers d3d9)
