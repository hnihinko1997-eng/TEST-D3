idf_component_register(
    SRCS "main.c"
         "dark_model.c"
         "dark_sprites.c"
         "dark_ui.c"
         "dark_audio.c"
         "dark_store.c"
    INCLUDE_DIRS "."
    REQUIRES bsp esp_hw_support esp_timer nvs_flash
)
