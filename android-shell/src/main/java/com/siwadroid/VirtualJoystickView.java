package com.siwadroid;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.MotionEvent;
import android.view.View;

/** Multi-touch-safe analogue stick with a normalised -1..1 output. */
public final class VirtualJoystickView extends View {
    public interface Listener { void onVector(float x, float y, boolean active); }

    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF bounds = new RectF();
    private Listener listener;
    private float centerX, centerY, radius, knobX, knobY;
    private float outputX, outputY;
    private int activePointer = MotionEvent.INVALID_POINTER_ID;
    private boolean active;

    public VirtualJoystickView(Context context) {
        super(context);
        setLayerType(View.LAYER_TYPE_HARDWARE, null);
        setContentDescription("Virtual analogue joystick");
    }

    public void setListener(Listener listener) { this.listener = listener; }

    @Override protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        centerX = w * 0.5f;
        centerY = h * 0.5f;
        radius = Math.max(1f, Math.min(w, h) * 0.43f);
        knobX = centerX;
        knobY = centerY;
    }

    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        float outer = radius;
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(0x553C526B);
        canvas.drawCircle(centerX, centerY, outer, paint);
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(Math.max(2f, radius * 0.025f));
        paint.setColor(0x887FA7D4);
        canvas.drawCircle(centerX, centerY, outer * 0.98f, paint);
        paint.setStrokeWidth(1f);
        canvas.drawCircle(centerX, centerY, outer * 0.56f, paint);
        paint.setColor(0x6688A8CC);
        canvas.drawLine(centerX - outer * 0.78f, centerY, centerX + outer * 0.78f, centerY, paint);
        canvas.drawLine(centerX, centerY - outer * 0.78f, centerX, centerY + outer * 0.78f, paint);
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(active ? 0xFFE1ECFA : 0xFFB9C8DA);
        canvas.drawCircle(knobX, knobY, outer * 0.34f, paint);
        paint.setColor(0x55334455);
        canvas.drawCircle(knobX, knobY, outer * 0.22f, paint);
    }

    @Override public boolean onTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        switch (action) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN:
                if (activePointer != MotionEvent.INVALID_POINTER_ID) return true;
                activePointer = event.getPointerId(event.getActionIndex());
                active = true;
                update(event.getX(event.getActionIndex()), event.getY(event.getActionIndex()));
                return true;
            case MotionEvent.ACTION_MOVE:
                if (activePointer == MotionEvent.INVALID_POINTER_ID) return false;
                int index = event.findPointerIndex(activePointer);
                if (index >= 0) update(event.getX(index), event.getY(index));
                return true;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
            case MotionEvent.ACTION_CANCEL:
                if (action == MotionEvent.ACTION_CANCEL
                        || event.getPointerId(event.getActionIndex()) == activePointer) {
                    activePointer = MotionEvent.INVALID_POINTER_ID;
                    active = false;
                    outputX = outputY = 0f;
                    knobX = centerX;
                    knobY = centerY;
                    notifyListener();
                    invalidate();
                }
                return true;
            default:
                return true;
        }
    }

    private void update(float x, float y) {
        float dx = x - centerX;
        float dy = y - centerY;
        float length = (float) Math.sqrt(dx * dx + dy * dy);
        float maximum = radius * 0.72f;
        if (length > maximum && length > 0f) {
            dx = dx / length * maximum;
            dy = dy / length * maximum;
        }
        knobX = centerX + dx;
        knobY = centerY + dy;
        outputX = clamp(dx / maximum);
        outputY = clamp(-dy / maximum);
        if (Math.abs(outputX) < 0.08f) outputX = 0f;
        if (Math.abs(outputY) < 0.08f) outputY = 0f;
        notifyListener();
        invalidate();
    }

    private void notifyListener() {
        if (listener != null) listener.onVector(outputX, outputY, active);
    }

    private static float clamp(float n) { return Math.max(-1f, Math.min(1f, n)); }
}
