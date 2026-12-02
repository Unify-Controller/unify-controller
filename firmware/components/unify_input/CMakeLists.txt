# Pure, hardware-independent input processing (debounce, stick math).
# No ESP-IDF APIs are allowed in this component so it can be unit tested on a PC.
idf_component_register(
    SRCS "src/debounce.c" "src/stick.c"
    INCLUDE_DIRS "include"
)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
