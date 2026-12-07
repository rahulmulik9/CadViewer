package com.rahul.cadviewer;

import android.content.Context;
import android.opengl.GLSurfaceView;
import android.util.AttributeSet;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/**
 * The 3D drawing area. OCCT's viewer (C++) draws into it.
 */
public class OcctView extends GLSurfaceView {

    public OcctView(Context context) {
        this(context, null);
    }

    public OcctView(Context context, AttributeSet attrs) {
        super(context, attrs);
        setEGLContextClientVersion(3);            // OpenGL ES 3.0
        setEGLConfigChooser(8, 8, 8, 8, 24, 0);   // colour + 24-bit depth buffer
        setPreserveEGLContextOnPause(true);       // keep 3D state when paused
        setRenderer(new OcctRenderer());
        setRenderMode(RENDERMODE_WHEN_DIRTY);     // redraw only when needed
    }

    /** Called by Android on the drawing thread; forwards everything to C++. */
    private static class OcctRenderer implements GLSurfaceView.Renderer {

        @Override
        public void onSurfaceCreated(GL10 unused, EGLConfig config) {
            nativeInit();
        }

        @Override
        public void onSurfaceChanged(GL10 unused, int width, int height) {
            nativeResize(width, height);
        }

        @Override
        public void onDrawFrame(GL10 unused) {
            nativeRedraw();
        }
    }

    // Implemented in native-lib.cpp
    private static native boolean nativeInit();
    private static native void nativeResize(int width, int height);
    private static native void nativeRedraw();
}