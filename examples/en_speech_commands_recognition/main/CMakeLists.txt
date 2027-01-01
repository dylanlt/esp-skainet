set(srcs
    main.c
    speech_commands_action.c
    )

set(requires
    hardware_driver
    esp_lcd
    esp_driver_gpio
    esp_driver_spi
    esp_lvgl_port
    lvgl
    )

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS include
                       REQUIRES ${requires})

component_compile_options(-w)