# CMake may retain implicit include paths from an older SDK in a warm tree.
# A dependency such as Iconv can then add the current SDK's C headers ahead of
# libc++ wrappers. Both path spellings below are already implicit in -isysroot.
if(APPLE AND IS_DIRECTORY "${CMAKE_OSX_SYSROOT}/usr/include")
    set(pocketzip_sdk_include "${CMAKE_OSX_SYSROOT}/usr/include")
    file(REAL_PATH "${pocketzip_sdk_include}" pocketzip_sdk_include_real)
    foreach(pocketzip_language C CXX OBJCXX)
        list(APPEND CMAKE_${pocketzip_language}_IMPLICIT_INCLUDE_DIRECTORIES
            "${pocketzip_sdk_include}" "${pocketzip_sdk_include_real}")
        list(REMOVE_DUPLICATES CMAKE_${pocketzip_language}_IMPLICIT_INCLUDE_DIRECTORIES)
    endforeach()
endif()
