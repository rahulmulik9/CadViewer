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
// All functions below run on the GLSurfaceView drawing thread.
// ---------------------------------------------------------------
static OcctViewer& viewer() {
    static OcctViewer* instance = new OcctViewer();
    return *instance;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_rahul_cadviewer_OcctView_nativeInit(JNIEnv*, jclass, jfloat density) {
    return viewer().init(density) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_rahul_cadviewer_OcctView_nativeResize(JNIEnv*, jclass, jint width, jint height) {
    viewer().resize(width, height);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_rahul_cadviewer_OcctView_nativeRedraw(JNIEnv*, jclass) {
    return viewer().redraw() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_rahul_cadviewer_OcctView_nativeTouchDown(JNIEnv*, jclass, jint id, jfloat x, jfloat y) {
    viewer().touchDown(id, x, y);
}

extern "C" JNIEXPORT void JNICALL
Java_com_rahul_cadviewer_OcctView_nativeTouchMove(JNIEnv*, jclass, jint id, jfloat x, jfloat y) {
    viewer().touchMove(id, x, y);
}

extern "C" JNIEXPORT void JNICALL
Java_com_rahul_cadviewer_OcctView_nativeTouchUp(JNIEnv*, jclass, jint id) {
    viewer().touchUp(id);
}

extern "C" JNIEXPORT void JNICALL
Java_com_rahul_cadviewer_OcctView_nativeFitAll(JNIEnv*, jclass) {
    viewer().fitAll();
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_rahul_cadviewer_OcctView_nativeLoadFile(JNIEnv* env, jclass, jstring jpath) {
    const char* path = env->GetStringUTFChars(jpath, nullptr);
    std::string error = viewer().loadFile(path);
    env->ReleaseStringUTFChars(jpath, path);
    return env->NewStringUTF(error.c_str());   // "" = success
}