package com.siwadroid;

/**
 * Normalised input contract shared by touch controls and physical controllers.
 * A future runtime adapter must translate these events to the selected guest
 * input API. Until then this bridge reports input locally and never pretends
 * that a game received it.
 */
public final class GameInputBridge {
    public interface Listener {
        void onAction(String action, boolean pressed);
        void onAxis(String axis, float x, float y);
    }

    private volatile Listener listener;

    public void setListener(Listener listener) { this.listener = listener; }

    public void action(String action, boolean pressed) {
        Listener target = listener;
        if (target != null) target.onAction(action, pressed);
    }

    public void axis(String axis, float x, float y) {
        Listener target = listener;
        if (target != null) target.onAxis(axis, clamp(x), clamp(y));
    }

    private static float clamp(float value) {
        if (Float.isNaN(value) || Float.isInfinite(value)) return 0f;
        return Math.max(-1f, Math.min(1f, value));
    }
}
