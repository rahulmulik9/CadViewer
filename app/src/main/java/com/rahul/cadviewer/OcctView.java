package com.rahul.cadviewer;

import android.content.Context;
import android.opengl.GLES20;
import android.opengl.GLSurfaceView;
import android.util.AttributeSet;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/**
 * The 3D drawing area. For now it only fills the screen with a colour,
 * to prove OpenGL ES works. In step 4.2 OCCT's viewer will draw here instead.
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

    /** Called by Android on a separate drawing thread. */
    private static class OcctRenderer implements GLSurfaceView.Renderer {

        @Override
        public void onSurfaceCreated(GL10 unused, EGLConfig config) {
            GLES20.glClearColor(0.20f, 0.30f, 0.40f, 1.0f);  // blue-grey background
        }

        @Override
        public void onSurfaceChanged(GL10 unused, int width, int height) {
            GLES20.glViewport(0, 0, width, height);
        }

        @Override
        public void onDrawFrame(GL10 unused) {
            GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT | GLES20.GL_DEPTH_BUFFER_BIT);
        }
    }
}