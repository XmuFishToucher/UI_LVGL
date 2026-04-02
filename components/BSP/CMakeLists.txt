set(src_dirs
            IIC
            LCD
            LED
            SPI
            UART
            LVGL
            XL9555)

set(include_dirs
            IIC
            LCD
            LED
            SPI
            UART
            LVGL
            XL9555)

set(requires
            driver
            lvgl)

idf_component_register(SRC_DIRS ${src_dirs} INCLUDE_DIRS ${include_dirs} REQUIRES ${requires})

component_compile_options(-ffast-math -O3 -Wno-error=format -Wno-format)