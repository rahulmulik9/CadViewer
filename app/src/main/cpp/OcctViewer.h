#pragma once

#include <string>

#include <AIS_InteractiveContext.hxx>
#include <AIS_ViewController.hxx>
#include <RWMesh_CafReader.hxx>
#include <TDocStd_Document.hxx>
#include <V3d_View.hxx>
#include <V3d_Viewer.hxx>

// OCCT 3D viewer drawing into the OpenGL ES surface of OcctView (Java).
// Inherits AIS_ViewController: OCCT's ready-made camera controller that
// turns touch points into rotate / zoom / pan.
// All methods must be called on the GLSurfaceView drawing thread.
class OcctViewer : public AIS_ViewController {
public:
    // Surface created: connect OCCT to the current OpenGL ES context.
    // theDensity: screen density (1.0 = 160 dpi), used for touch tolerances.
    bool init(float theDensity);

    // Surface size changed (first show, rotation, back from background).
    void resize(int width, int height);

    // Draw one frame. Returns true if another frame is needed right away.
    bool redraw();

    // Touch input (pixel coordinates inside the view).
    void touchDown(int id, float x, float y);
    void touchMove(int id, float x, float y);
    void touchUp(int id);

    // Zoom so the whole model fits the screen.
    void fitAll();

    // Load a model file and show it instead of the current one.
    // Returns "" on success, otherwise an error message for the user.
    std::string loadFile(const std::string& path);

private:
    // Step 4.3 test: show a 10 x 20 x 30 box (removed later when files load).
    void showTestBox();

    // Readers
    std::string loadStep(const std::string& path);                 // STEP (exact CAD geometry)
    std::string loadMesh(const std::string& path,                  // glTF/GLB, OBJ, WRL (triangles)
                         const Handle(RWMesh_CafReader)& reader,
                         const char* formatName);

    // Replace whatever is shown with the shapes of an XCAF document.
    // showEdges: draw face outlines (useful for CAD, noisy for meshes).
    void showDocument(const Handle(TDocStd_Document)& doc, bool showEdges);

    Handle(V3d_Viewer)             myViewer;
    Handle(V3d_View)               myView;
    Handle(AIS_InteractiveContext) myContext;

    // The loaded model (kept alive while it is displayed)
    Handle(TDocStd_Document)       myDoc;

    // The EGL surface OCCT is currently drawing into (EGLSurface).
    // Android replaces it on rotation / resume, so we compare and re-attach.
    void* myEglSurface = nullptr;
};