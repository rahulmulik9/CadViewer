#include "OcctViewer.h"

#include <AIS_Shape.hxx>
#include <Aspect_NeutralWindow.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <Message.hxx>
#include <Message_Messenger.hxx>
#include <Message_PrinterSystemLog.hxx>
#include <OpenGl_GraphicDriver.hxx>
#include <Quantity_Color.hxx>
#include <RWGltf_CafReader.hxx>
#include <RWObj_CafReader.hxx>
#include <VrmlAPI_CafReader.hxx>
#include <STEPCAFControl_Reader.hxx>
#include <XCAFApp_Application.hxx>
#include <XCAFDoc_DocumentTool.hxx>
#include <XCAFDoc_ShapeTool.hxx>
#include <XCAFPrs_AISObject.hxx>

#include <algorithm>
#include <cctype>

#include <EGL/egl.h>

bool OcctViewer::init(float theDensity) {
    // Send OCCT messages to Logcat (tag "CadViewer"), once
    static bool isLogReady = false;
    if (!isLogReady) {
        Message::DefaultMessenger()->AddPrinter(new Message_PrinterSystemLog("CadViewer"));
        isLogReady = true;
    }

    // Touch tolerances scale with screen density (bigger on high-dpi screens)
    SetTouchToleranceScale(theDensity);

    // 1. Find the OpenGL ES context that GLSurfaceView made current on this thread
    EGLDisplay eglDisplay = eglGetCurrentDisplay();
    EGLContext eglContext = eglGetCurrentContext();
    EGLSurface eglSurface = eglGetCurrentSurface(EGL_DRAW);
    if (eglDisplay == EGL_NO_DISPLAY || eglContext == EGL_NO_CONTEXT || eglSurface == EGL_NO_SURFACE) {
        Message::SendFail("OcctViewer: no active EGL context");
        return false;
    }

    EGLint width = 0, height = 0, configId = 0;
    eglQuerySurface(eglDisplay, eglSurface, EGL_WIDTH, &width);
    eglQuerySurface(eglDisplay, eglSurface, EGL_HEIGHT, &height);
    eglQuerySurface(eglDisplay, eglSurface, EGL_CONFIG_ID, &configId);

    const EGLint configAttribs[] = {EGL_CONFIG_ID, configId, EGL_NONE};
    EGLConfig eglConfig = nullptr;
    EGLint numConfigs = 0;
    if (eglChooseConfig(eglDisplay, configAttribs, &eglConfig, 1, &numConfigs) != EGL_TRUE) {
        Message::SendFail("OcctViewer: EGL config not found");
        return false;
    }

    // 2. Viewer already exists: Android gave us a new OpenGL context
    if (!myViewer.IsNull()) {
        Handle(OpenGl_GraphicDriver) driver = Handle(OpenGl_GraphicDriver)::DownCast(myViewer->Driver());
        Handle(Aspect_NeutralWindow) window = Handle(Aspect_NeutralWindow)::DownCast(myView->Window());
        if (!driver->InitEglContext(eglDisplay, eglContext, eglConfig)) {
            Message::SendFail("OcctViewer: cannot re-attach to EGL context");
            return false;
        }
        window->SetSize(width, height);
        myView->SetWindow(window, eglContext);
        myEglSurface = eglSurface;
        return true;
    }

    // 3. First time: create the OCCT graphic driver on top of the existing context
    Handle(OpenGl_GraphicDriver) driver = new OpenGl_GraphicDriver(nullptr, false);
    driver->ChangeOptions().buffersNoSwap      = true;   // GLSurfaceView swaps buffers itself
    driver->ChangeOptions().buffersOpaqueAlpha = true;
    driver->ChangeOptions().useSystemBuffer    = false;
    if (!driver->InitEglContext(eglDisplay, eglContext, eglConfig)) {
        Message::SendFail("OcctViewer: cannot attach to EGL context");
        return false;
    }

    // 4. Viewer (scene with lights), context (objects shown) and view (camera)
    myViewer = new V3d_Viewer(driver);
    myViewer->SetDefaultLights();
    myViewer->SetLightOn();

    myContext = new AIS_InteractiveContext(myViewer);

    Handle(Aspect_NeutralWindow) window = new Aspect_NeutralWindow();
    window->SetSize(width, height);

    myView = myViewer->CreateView();
    myView->SetWindow(window, eglContext);
    myEglSurface = eglSurface;

    // Background: vertical gradient, dark blue-grey (top) to light grey (bottom)
    myView->SetBgGradientColors(Quantity_Color(0.15, 0.20, 0.30, Quantity_TOC_RGB),
                                Quantity_Color(0.75, 0.78, 0.82, Quantity_TOC_RGB),
                                Aspect_GradientFillMethod_Vertical);

    // Step 4.3 test object
    showTestBox();

    Message::SendInfo("OcctViewer: initialized");
    return true;
}

void OcctViewer::showTestBox() {
    // 1. Geometry: a 10 x 20 x 30 box (same as the step 3.4 test)
    TopoDS_Shape box = BRepPrimAPI_MakeBox(10.0, 20.0, 30.0).Shape();

    // 2. Presentation: how it looks on screen
    Handle(AIS_Shape) shape = new AIS_Shape(box);
    shape->SetColor(Quantity_Color(0.30, 0.55, 0.85, Quantity_TOC_RGB));  // steel blue
    shape->Attributes()->SetFaceBoundaryDraw(true);                        // dark edges on faces

    // 3. Show it shaded (not wireframe), no selection, no immediate redraw
    myContext->Display(shape, AIS_Shaded, -1, false);

    // 4. Camera: isometric view from front-right-top, zoomed to fit with 10% margin
    myView->SetProj(V3d_XposYnegZpos);
    myView->FitAll(0.1, false);
}

void OcctViewer::resize(int width, int height) {
    if (myView.IsNull()) {
        return;
    }
    Handle(Aspect_NeutralWindow) window = Handle(Aspect_NeutralWindow)::DownCast(myView->Window());
    window->SetSize(width, height);

    // GLSurfaceView creates a NEW drawing surface when the size changes
    // (rotation) or when the app returns from background. OCCT remembers the
    // surface it was attached to, so re-attach the view to the new one.
    EGLSurface currentSurface = eglGetCurrentSurface(EGL_DRAW);
    if (currentSurface != EGL_NO_SURFACE && currentSurface != myEglSurface) {
        myView->SetWindow(window, eglGetCurrentContext());
        myEglSurface = currentSurface;
        Message::SendInfo("OcctViewer: re-attached to new surface");
    }

    myView->MustBeResized();
    myView->Invalidate();
}

bool OcctViewer::redraw() {
    if (myView.IsNull()) {
        return false;
    }
    // GLSurfaceView gives us a fresh back buffer every frame, so always draw
    // the full picture. FlushViewEvents applies the queued touch input to the
    // camera and then redraws the (invalidated) view.
    myView->Invalidate();
    FlushViewEvents(myContext, myView, true);

    // AIS_ViewController may ask for another frame (e.g. smooth animation)
    return toAskNextFrame();
}

void OcctViewer::touchDown(int id, float x, float y) {
    AddTouchPoint(static_cast<size_t>(id), NCollection_Vec2<double>(x, y));
}

void OcctViewer::touchMove(int id, float x, float y) {
    UpdateTouchPoint(static_cast<size_t>(id), NCollection_Vec2<double>(x, y));
}

void OcctViewer::touchUp(int id) {
    RemoveTouchPoint(static_cast<size_t>(id));
}

void OcctViewer::fitAll() {
    if (myView.IsNull()) {
        return;
    }
    myView->FitAll(0.1, false);
    myView->Invalidate();
}
// ---------------------------------------------------------------
// Loading files
// ---------------------------------------------------------------

std::string OcctViewer::loadFile(const std::string& path) {
    if (myContext.IsNull()) {
        return "Viewer is not ready yet";
    }

    // File type from the extension, lower case ("Part.STEP" -> "step")
    std::string ext;
    const size_t dot = path.find_last_of('.');
    if (dot != std::string::npos) {
        ext = path.substr(dot + 1);
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    }

    if (ext == "step" || ext == "stp") {
        return loadStep(path);
    }
    if (ext == "glb" || ext == "gltf") {
        return loadMesh(path, new RWGltf_CafReader(), "glTF");
    }
    if (ext == "obj") {
        return loadMesh(path, new RWObj_CafReader(), "OBJ");
    }
    if (ext == "wrl" || ext == "vrml") {
        return loadMesh(path, new VrmlAPI_CafReader(), "VRML");
    }
    return "Unsupported file type: ." + ext;
}

std::string OcctViewer::loadStep(const std::string& path) {
    Message::SendInfo(TCollection_AsciiString("OcctViewer: reading STEP ") + path.c_str());

    // 1. New empty XCAF document (holds shapes + colours + names + assembly tree)
    Handle(XCAFApp_Application) app = XCAFApp_Application::GetApplication();
    Handle(TDocStd_Document) doc;
    app->NewDocument("BinXCAF", doc);

    // 2. Read the STEP file into the document, with colours, names and layers
    STEPCAFControl_Reader reader;
    reader.SetColorMode(true);
    reader.SetNameMode(true);
    reader.SetLayerMode(true);

    if (reader.ReadFile(path.c_str()) != IFSelect_RetDone) {
        app->Close(doc);
        return "Cannot read STEP file (file damaged or not STEP)";
    }
    if (!reader.Transfer(doc)) {
        app->Close(doc);
        return "STEP file contains no shapes that can be shown";
    }

    // 3. Show it (with face outlines: CAD faces are meaningful)
    showDocument(doc, true);
    Message::SendInfo("OcctViewer: STEP loaded");
    return "";
}

std::string OcctViewer::loadMesh(const std::string& path,
                                 const Handle(RWMesh_CafReader)& reader,
                                 const char* formatName) {
    Message::SendInfo(TCollection_AsciiString("OcctViewer: reading ") + formatName + " " + path.c_str());

    // 1. New empty XCAF document
    Handle(XCAFApp_Application) app = XCAFApp_Application::GetApplication();
    Handle(TDocStd_Document) doc;
    app->NewDocument("BinXCAF", doc);

    // 2. Convert into OCCT's usual convention: millimetres, Z up.
    //    (glTF is metres + Y up; each reader already knows its file convention.)
    reader->SetDocument(doc);
    reader->SetSystemLengthUnit(0.001);                          // 1 unit = 1 mm
    reader->SetSystemCoordinateSystem(RWMesh_CoordinateSystem_Zup);
    reader->SetFillIncompleteDocument(true);                     // show what could be read

    if (!reader->Perform(path.c_str(), Message_ProgressRange())) {
        app->Close(doc);
        return std::string("Cannot read ") + formatName + " file (damaged or unsupported content)";
    }

    // 3. Show it (no face outlines: mesh "faces" are just triangle groups)
    showDocument(doc, false);
    Message::SendInfo(TCollection_AsciiString("OcctViewer: ") + formatName + " loaded");
    return "";
}

void OcctViewer::showDocument(const Handle(TDocStd_Document)& doc, bool showEdges) {
    // Remove the previous model (or the test box) and free its document
    myContext->RemoveAll(false);
    if (!myDoc.IsNull()) {
        XCAFApp_Application::GetApplication()->Close(myDoc);
    }
    myDoc = doc;

    // One presentation per top-level shape ("free shape") of the document.
    // XCAFPrs_AISObject reads colours from the document; OCCT turns the exact
    // geometry into triangles automatically when it is shown shaded.
    Handle(XCAFDoc_ShapeTool) shapeTool = XCAFDoc_DocumentTool::ShapeTool(doc->Main());
    NCollection_Sequence<TDF_Label> freeShapes;
    shapeTool->GetFreeShapes(freeShapes);

    for (const TDF_Label& label : freeShapes) {
        Handle(XCAFPrs_AISObject) object = new XCAFPrs_AISObject(label);
        object->Attributes()->SetFaceBoundaryDraw(showEdges);
        myContext->Display(object, AIS_Shaded, -1, false);
    }

    // Camera: isometric, fit the whole model
    myView->SetProj(V3d_XposYnegZpos);
    myView->FitAll(0.1, false);
    myView->Invalidate();
}