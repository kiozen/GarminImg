set(TARGET_NAME decodeimg)

set(SRCS
    main.cpp
    Garmin.cpp
    CGarminDecoder.cpp
    CGarminPolygon.cpp
    CGarminRaster.cpp
    IGarminStrTbl.cpp
    CGarminStrTbl6.cpp
    CGarminStrTbl8.cpp
    CGarminStrTblUtf8.cpp
)

set(HDRS
    version.h
    Garmin.h
    Platform.h
    CGarminDecoder.h
    CGarminPolygon.h
    CGarminRaster.h
    CFuzzyMap.h
    CException.h
    IGarminStrTbl.h
    CGarminStrTbl6.h
    CGarminStrTbl8.h
    CGarminStrTblUtf8.h
)

include_directories(
    SYSTEM # this prevents warnings from non-QMS headers
    ../srcCommon
)

add_executable( ${TARGET_NAME}
    ${SRCS}
    ${HDRS}
)

target_link_libraries( ${TARGET_NAME}
    GDAL::GDAL
    PROJ::proj
    Iconv::Iconv
    common
)

target_compile_definitions(${TARGET_NAME} PUBLIC
    -DVER_MAJOR=${PROJECT_VERSION_MAJOR}
    -DVER_MINOR=${PROJECT_VERSION_MINOR}
    -DVER_STEP=${PROJECT_VERSION_PATCH}
    -DAPPLICATION_NAME=${TARGET_NAME}
)

