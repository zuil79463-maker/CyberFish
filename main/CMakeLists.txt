idf_component_register(SRCS "game.c" "app_main.c" "aquarium.c" "viewer.c" "render/renderer.c"
                            "drivers/display.c" "drivers/motion.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES driver esp_timer nvs_flash)
set(models "${CMAKE_CURRENT_BINARY_DIR}/models.c")
add_custom_command(OUTPUT "${models}"
    COMMAND "${PYTHON}" "${PROJECT_DIR}/tools/models.py" "${models}"
    DEPENDS "${PROJECT_DIR}/tools/models.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/fish/catalog.dat"
    VERBATIM)
target_sources(${COMPONENT_LIB} PRIVATE "${models}")
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -Wshadow)
option(SHOWFISH_CHECK_MODELS "Run a full model sweep on boot" OFF)
if(SHOWFISH_CHECK_MODELS)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE SHOWFISH_CHECK_MODELS)
endif()
