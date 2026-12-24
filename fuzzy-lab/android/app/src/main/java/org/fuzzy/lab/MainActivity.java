package org.fuzzy.lab;

import android.app.Activity;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.widget.FrameLayout;
import android.widget.TextView;

public final class MainActivity extends Activity implements SurfaceHolder.Callback {
    static {
        System.loadLibrary("fuzzy_lab");
    }

    private SurfaceView surfaceView;
    private TextView status;

    private native void nativeStart(Surface surface);
    private native void nativeStop();
    private native void nativeTouch(int action, float x, float y);

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().getDecorView().setSystemUiVisibility(
            5894 | 512 | 1024 | 4096
        );

        FrameLayout root = new FrameLayout(this);
        surfaceView = new SurfaceView(this);
        surfaceView.getHolder().addCallback(this);
        root.addView(surfaceView, new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT,
            FrameLayout.LayoutParams.MATCH_PARENT
        ));

        status = new TextView(this);
        status.setText("FUZZY ANDROID LAB 0.1  |  Vulkan device probe");
        status.setTextColor(0xFFFFFFFF);
        status.setTextSize(12);
        status.setPadding(18, 14, 18, 14);
        root.addView(status);
        setContentView(root);

        surfaceView.setOnTouchListener((view, event) -> {
            nativeTouch(event.getActionMasked(), event.getX(), event.getY());
            return true;
        });
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        nativeStart(holder.getSurface());
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        // The native probe is recreated on surface destruction/recreation.
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        nativeStop();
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
