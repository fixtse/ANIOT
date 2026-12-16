idf_component_register(SRCS "main.c" INCLUDE_DIRS ".")
if(LIGHT_SLEEP)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LIGHT_SLEEP=1)
endif()
