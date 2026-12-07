#pragma once

#include <AIS_InteractiveContext.hxx>
#include <V3d_View.hxx>
#include <V3d_Viewer.hxx>

// OCCT 3D viewer drawing into the OpenGL ES surface of OcctView (Java).
// All methods must be called on the GLSurfaceView drawing thread.
class OcctViewer {
public:
    // Surface created: connect OCCT to the current OpenGL ES context.
    bool init();

    // Surface size changed (first show, rotation, back from background).
    void resize(int width, int height);

    // Draw one frame.
    void redraw();

private:
    // Step 4.3 test: show a 10 x 20 x 30 box (removed later when files load).
    void showTestBox();

    Handle(V3d_Viewer)             myViewer;
    Handle(V3d_View)               myView;
    Handle(AIS_InteractiveContext) myContext;

    // The EGL surface OCCT is currently drawing into (EGLSurface).
    // Android replaces it on rotation / resume, so we compare and re-attach.
    void* myEglSurface = nullptr;
};