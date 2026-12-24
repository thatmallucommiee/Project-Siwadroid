package org.fuzzy.lab;

import android.app.Activity;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;

public final class MainActivity extends Activity implements SurfaceHolder.Callback {
    static {
        System.loadLibrary("fuzzy_lab");
    }

    private SurfaceView surfaceView;

    private native void nativeStart(Surface surface);
    private native void nativeStop();
    private native void nativeTouch(int action, float x, float y);

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().getDecorView().setSystemUiVisibility(
            5894 | 512 | 1024 | 4096
        );

        surfaceView = new SurfaceView(this);
        surfaceView.getHolder().addCallback(this);
        surfaceView.setOnTouchListener((view, event) -> {
            nativeTouch(event.getActionMasked(), event.getX(), event.getY());
            return true;
        });
        // Keep diagnostics in logcat; avoid a second rendered UI overlay.
        setContentView(surfaceView);
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        nativeStart(holder.getSurface());
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        // A surface resize/recreation is handled by the lifecycle callback.
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        nativeStop();
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (surfaceView != null) {
            Surface surface = surfaceView.getHolder().getSurface();
            if (surface != null && surface.isValid()) {
                nativeStart(surface);
            }
        }
    }

    @Override
    protected void onPause() {
        nativeStop();
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        nativeStop();
        super.onDestroy();
    }
}
