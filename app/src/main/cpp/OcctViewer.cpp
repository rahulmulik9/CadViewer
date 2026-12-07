#include "OcctViewer.h"

#include <AIS_Shape.hxx>
#include <Aspect_NeutralWindow.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <Message.hxx>
#include <Message_Messenger.hxx>
#include <Message_PrinterSystemLog.hxx>
#include <OpenGl_GraphicDriver.hxx>
#include <Quantity_Color.hxx>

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