set(srcs
    main.c
    speech_commands_action.c
    ui.c
    ui_display.c
    wifi_link.c
    )

set(requires
    hardware_driver
    # bsp_board.h pulls in the codec headers, and hardware_driver's codec dependency is private
    esp_codec_dev
    esp_lcd
    esp_driver_gpio
    esp_driver_spi
    esp_lvgl_port
    lvgl
    esp_wifi
    esp_netif
    esp_event
    esp_timer
    nvs_flash
    lwip
    )

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS include
                       REQUIRES ${requires})

component_compile_options(-w)