# 将当前目录下的源文件添加到变量中
file(GLOB PHOTORESISTOR_SOURCES "*.c")

# 将当前目录添加到头文件包含路径
target_include_directories(${PROJECT_NAME} PUBLIC .)

# 将源文件添加到项目中
target_sources(${PROJECT_NAME} PRIVATE ${PHOTORESISTOR_SOURCES})