file(GLOB SSD1306_SOURCES "*.c")
target_include_directories(${PROJECT_NAME} PUBLIC .)
target_sources(${PROJECT_NAME} PRIVATE ${SSD1306_SOURCES})