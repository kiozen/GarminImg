set(TARGET_NAME common)

set(SRCS
    proj_x.cpp
)

set(HDRS
    point.h
    proj_x.h
)

add_library( ${TARGET_NAME} STATIC
    ${SRCS}
    ${HDRS}
)

target_link_libraries( ${TARGET_NAME}
    PROJ::proj
)
