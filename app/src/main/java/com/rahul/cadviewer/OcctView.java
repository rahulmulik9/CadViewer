package com.rahul.cadviewer;

import android.content.Context;
import android.net.Uri;
import android.opengl.GLSurfaceView;
import android.util.AttributeSet;
import android.view.GestureDetector;
import android.view.MotionEvent;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/**
 * The 3D drawing area. OCCT's viewer (C++) draws into it.
 * Touch events are passed to OCCT's camera controller on the drawing thread.
 */
public class OcctView extends GLSurfaceView {

    /** Result of loadModel(), delivered on the UI thread. */
    public interface LoadListener {
        /** @param error "" on success, otherwise a message for the user */
        void onLoaded(String error);
    }

    private final GestureDetector gestureDetector;

    public OcctView(Context context) {
        this(context, null);
    }

    public OcctView(Context context, AttributeSet attrs) {
        super(context, attrs);
        setEGLContextClientVersion(3);            // OpenGL ES 3.0
        setEGLConfigChooser(8, 8, 8, 8, 24, 0);   // colour + 24-bit depth buffer
        setPreserveEGLContextOnPause(true);       // keep 3D state when paused

        float density = getResources().getDisplayMetrics().density;
        setRenderer(new OcctRenderer(this, density));
        setRenderMode(RENDERMODE_WHEN_DIRTY);     // redraw only when needed

        // Double tap -> fit model to screen
        gestureDetector = new GestureDetector(context, new GestureDetector.SimpleOnGestureListener() {
            @Override
            public boolean onDoubleTap(MotionEvent e) {
                queueEvent(OcctView::nativeFitAll);
                requestRender();
                return true;
            }
        });
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        gestureDetector.onTouchEvent(event);

        // Copy the values now: Android reuses the MotionEvent object afterwards.
        // queueEvent runs the code later on the drawing thread, where OCCT lives.
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN: {
                final int index = event.getActionIndex();
                final int id = event.getPointerId(index);
                final float x = event.getX(index);
                final float y = event.getY(index);
                queueEvent(() -> nativeTouchDown(id, x, y));
                break;
            }
            case MotionEvent.ACTION_MOVE: {
                final int count = event.getPointerCount();
                final int[] ids = new int[count];
                final float[] xs = new float[count];
                final float[] ys = new float[count];
                for (int i = 0; i < count; i++) {
                    ids[i] = event.getPointerId(i);
                    xs[i] = event.getX(i);
                    ys[i] = event.getY(i);
                }
                queueEvent(() -> {
                    for (int i = 0; i < count; i++) {
                        nativeTouchMove(ids[i], xs[i], ys[i]);
                    }
                });
                break;
            }
            case MotionEvent.ACTION_UP:
                performClick();   // accessibility: a full tap counts as a click
                // fall through
            case MotionEvent.ACTION_POINTER_UP: {
                final int id = event.getPointerId(event.getActionIndex());
                queueEvent(() -> nativeTouchUp(id));
                break;
            }
            case MotionEvent.ACTION_CANCEL: {
                final int count = event.getPointerCount();
                final int[] ids = new int[count];
                for (int i = 0; i < count; i++) {
                    ids[i] = event.getPointerId(i);
                }
                queueEvent(() -> {
                    for (int id : ids) {
                        nativeTouchUp(id);
                    }
                });
                break;
            }
            default:
                break;
        }
        requestRender();
        return true;
    }

    @Override
    public boolean performClick() {
        return super.performClick();
    }

    /**
     * Load a model picked by the user.
     * Runs on the drawing thread (OCCT lives there): the 3D view pauses while
     * loading, but the UI thread stays free, so the loading spinner keeps turning.
     */
    public void loadModel(Uri uri, String fileName, LoadListener listener) {
        final Context appContext = getContext().getApplicationContext();
        queueEvent(() -> {
            String error;
            try {
                File file = copyToCache(appContext, uri, fileName);
                error = nativeLoadFile(file.getAbsolutePath());
            } catch (IOException e) {
                error = "Cannot read file: " + e.getMessage();
            }
            final String result = error;
            post(() -> listener.onLoaded(result));   // back to the UI thread
            requestRender();
        });
    }

    /**
     * Android gives us a content:// link, not a file path. OCCT needs a real
     * file, so copy it into the app's cache folder, keeping the extension
     * (OCCT picks the reader from it).
     */
    private static File copyToCache(Context context, Uri uri, String fileName) throws IOException {
        String ext = "";
        int dot = fileName.lastIndexOf('.');
        if (dot >= 0) {
            ext = fileName.substring(dot);   // e.g. ".step"
        }
        File out = new File(context.getCacheDir(), "model" + ext);

        try (InputStream in = context.getContentResolver().openInputStream(uri);
             OutputStream os = new FileOutputStream(out)) {
            if (in == null) {
                throw new IOException("file cannot be opened");
            }
            byte[] buffer = new byte[64 * 1024];
            int n;
            while ((n = in.read(buffer)) > 0) {
                os.write(buffer, 0, n);
            }
        }
        return out;
    }

    /** Called by Android on the drawing thread; forwards everything to C++. */
    private static class OcctRenderer implements GLSurfaceView.Renderer {
        private final GLSurfaceView view;
        private final float density;

        OcctRenderer(GLSurfaceView view, float density) {
            this.view = view;
            this.density = density;
        }

        @Override
        public void onSurfaceCreated(GL10 unused, EGLConfig config) {
            nativeInit(density);
        }

        @Override
        public void onSurfaceChanged(GL10 unused, int width, int height) {
            nativeResize(width, height);
        }

        @Override
        public void onDrawFrame(GL10 unused) {
            if (nativeRedraw()) {
                view.requestRender();   // OCCT wants another frame (animation)
            }
        }
    }

    // Implemented in native-lib.cpp (all run on the drawing thread)
    private static native boolean nativeInit(float density);
    private static native void nativeResize(int width, int height);
    private static native boolean nativeRedraw();
    private static native void nativeTouchDown(int id, float x, float y);
    private static native void nativeTouchMove(int id, float x, float y);
    private static native void nativeTouchUp(int id);
    private static native void nativeFitAll();
    private static native String nativeLoadFile(String path);
}