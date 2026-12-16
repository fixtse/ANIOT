set(sensor_dir "${CMAKE_CURRENT_LIST_DIR}/../../../p4_i2c/espidf/main")
idf_component_register(SRCS "main.c" "${sensor_dir}/sht.c" INCLUDE_DIRS "${sensor_dir}")
