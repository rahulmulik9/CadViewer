#include "OcctViewer.h"

#include <Aspect_NeutralWindow.hxx>
#include <Message.hxx>
#include <Message_Messenger.hxx>
#include <Message_PrinterSystemLog.hxx>
#include <OpenGl_GraphicDriver.hxx>
#include <Quantity_Color.hxx>

#include <EGL/egl.h>

bool OcctViewer::init() {
    // Send OCCT messages to Logcat (tag "CadViewer"), once
    static bool isLogReady = false;
    if (!isLogReady) {
        Message::DefaultMessenger()->AddPrinter(new Message_PrinterSystemLog("CadViewer"));
        isLogReady = true;
    }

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

    Message::SendInfo("OcctViewer: initialized");
    return true;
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

void OcctViewer::redraw() {
    if (!myView.IsNull()) {
        myView->Redraw();
    }
}