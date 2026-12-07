cmake_minimum_required(VERSION 3.22.1)
project("cadviewer")

# ---------------------------------------------------------------
# OCCT location: one folder per processor type (ABI)
#   install/arm64-v8a  -> phones
#   install/x86_64     -> emulator
# ANDROID_ABI is filled in by Android Studio for each build.
# ---------------------------------------------------------------
set(OCCT_ROOT "D:/Personal/Code/occt-android/install/${ANDROID_ABI}")

if(NOT EXISTS "${OCCT_ROOT}/lib/libTKernel.so")
    message(FATAL_ERROR "OCCT not found for ${ANDROID_ABI} in ${OCCT_ROOT}")
endif()

# The 28 OCCT libraries the viewer needs (readers + meshing + viewer + dependencies)
set(OCCT_LIBS
        TKernel TKMath
        TKG2d TKG3d TKGeomBase TKGeomAlgo TKBRep TKTopAlgo TKPrim TKBO TKShHealing TKHLR
        TKMesh
        TKCDF TKLCAF TKCAF TKVCAF TKXCAF
        TKDE TKXSBase TKDESTEP TKRWMesh TKDEGLTF TKDEOBJ TKDEVRML
        TKService TKV3d TKOpenGles
)

# Tell CMake about each prebuilt OCCT library
foreach(lib ${OCCT_LIBS})
    add_library(${lib} SHARED IMPORTED)
    set_target_properties(${lib} PROPERTIES
            IMPORTED_LOCATION "${OCCT_ROOT}/lib/lib${lib}.so")
endforeach()

# Our own C++ code
add_library(${CMAKE_PROJECT_NAME} SHARED
        native-lib.cpp
        OcctViewer.cpp)          # ADDED

# Where OCCT's header files (.hxx) are
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
        "${OCCT_ROOT}/include/opencascade")

# Link our code with OCCT and Android system libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
        ${OCCT_LIBS}
        EGL                      # ADDED: Android's OpenGL context library
        GLESv3                   # ADDED: OpenGL ES 3
        android
        log)