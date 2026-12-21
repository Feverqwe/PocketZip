add_library(pocketzip_overwrite_question STATIC
    src/fileops/overwrite/overwritequestion.cpp
    src/fileops/overwrite/overwritequestion.h)
set_target_properties(pocketzip_overwrite_question PROPERTIES AUTOMOC OFF AUTOUIC OFF)
target_compile_features(pocketzip_overwrite_question PUBLIC cxx_std_23)
target_include_directories(pocketzip_overwrite_question PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(pocketzip_overwrite_question PUBLIC Qt6::Core pocketzip_native_types
    PRIVATE pocketzip_common)
