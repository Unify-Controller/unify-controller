idf_component_register(
    SRCS
        "main.c"
        "hs_buttons.c"
        "hs_stick.c"
        "hs_input_task.c"
        "hs_telemetry.c"
    INCLUDE_DIRS "."
    REQUIRES
        unify_input
        unify_protocol
        esp_driver_gpio
        esp_driver_gptimer
        esp_adc
        esp_timer
        esp_app_format
)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
