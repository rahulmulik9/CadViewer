#include <jni.h>
#include <string>

// OCCT headers
#include <Standard_VersionInfo.hxx>   // OCCT version
#include <BRepPrimAPI_MakeBox.hxx>    // make a box
#include <BRepGProp.hxx>              // measure a shape
#include <GProp_GProps.hxx>

extern "C" JNIEXPORT jstring JNICALL
Java_com_rahul_cadviewer_MainActivity_stringFromJNI(
        JNIEnv* env,
        jobject /* this */) {

    // Test 1: ask OCCT for its version
    std::string text = "OCCT ";
    text += OCCT_Version_String_Complete();

    // Test 2: build a 10 x 20 x 30 box and calculate its volume (should be 6000)
    TopoDS_Shape box = BRepPrimAPI_MakeBox(10.0, 20.0, 30.0).Shape();
    GProp_GProps props;
    BRepGProp::VolumeProperties(box, props);
    text += "\nBox volume: " + std::to_string(static_cast<int>(props.Mass()));

    return env->NewStringUTF(text.c_str());
}