cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smart_clock)

target_sources(app PRIVATE
        src/main.c
        src/app/ui.c
        src/app/input.c
        src/drivers/buttons.c
        src/drivers/display.c
        src/drivers/rgb_lcd.c
        src/drivers/buzzer.c
        src/drivers/sensors.c
        src/clock/clock_app.c
        src/clock/alarm.c
        src/clock/location.c
        src/net/http_client.c
        src/net/net_time.c
        src/net/weather.c
        src/net/news.c )

target_include_directories(app PRIVATE
        src/app
        src/drivers
        src/clock
        src/net )