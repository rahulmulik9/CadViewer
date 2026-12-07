#include <jni.h>
#include <string>

// OCCT headers
#include <Standard_VersionInfo.hxx>   // OCCT version
#include <BRepPrimAPI_MakeBox.hxx>    // make a box
#include <BRepGProp.hxx>              // measure a shape
#include <GProp_GProps.hxx>

#include "OcctViewer.h"

// ---------------------------------------------------------------
// Test text shown in the top-left (from step 3.4)
// ---------------------------------------------------------------
extern "C" JNIEXPORT jstring JNICALL
Java_com_rahul_cadviewer_MainActivity_stringFromJNI(
        JNIEnv* env,
        jobject /* this */) {

    std::string text = "OCCT ";
    text += OCCT_Version_String_Complete();

    TopoDS_Shape box = BRepPrimAPI_MakeBox(10.0, 20.0, 30.0).Shape();
    GProp_GProps props;
    BRepGProp::VolumeProperties(box, props);
    text += "\nBox volume: " + std::to_string(static_cast<int>(props.Mass()));

    return env->NewStringUTF(text.c_str());
}

// ---------------------------------------------------------------
// 3D viewer: one viewer for the whole app.
// Created once and never deleted, so it survives screen rotation.
// ---------------------------------------------------------------
static OcctViewer& viewer() {
    static OcctViewer* instance = new OcctViewer();
    return *instance;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_rahul_cadviewer_OcctView_nativeInit(JNIEnv*, jclass) {
    return viewer().init() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_rahul_cadviewer_OcctView_nativeResize(JNIEnv*, jclass, jint width, jint height) {
    viewer().resize(width, height);
}

extern "C" JNIEXPORT void JNICALL
Java_com_rahul_cadviewer_OcctView_nativeRedraw(JNIEnv*, jclass) {
    viewer().redraw();
}