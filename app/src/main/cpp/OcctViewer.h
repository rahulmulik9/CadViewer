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

    // Surface size changed (first show, rotation).
    void resize(int width, int height);

    // Draw one frame.
    void redraw();

private:
    Handle(V3d_Viewer)             myViewer;
    Handle(V3d_View)               myView;
    Handle(AIS_InteractiveContext) myContext;
};