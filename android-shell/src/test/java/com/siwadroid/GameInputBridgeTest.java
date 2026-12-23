package com.siwadroid;

import org.junit.Test;
import static org.junit.Assert.*;

public class GameInputBridgeTest {
    @Test public void forwardsButtonPressAndRelease() {
        GameInputBridge bridge = new GameInputBridge();
        StringBuilder events = new StringBuilder();
        bridge.setListener(new GameInputBridge.Listener() {
            @Override public void onAction(String action, boolean pressed) {
                events.append(action).append(pressed ? ":down;" : ":up;");
            }
            @Override public void onAxis(String axis, float x, float y) { }
        });
        bridge.action("attack", true);
        bridge.action("attack", false);
        assertEquals("attack:down;attack:up;", events.toString());
    }

    @Test public void clampsAxisAndRejectsNonFiniteValues() {
        GameInputBridge bridge = new GameInputBridge();
        final float[] actual = new float[2];
        bridge.setListener(new GameInputBridge.Listener() {
            @Override public void onAction(String action, boolean pressed) { }
            @Override public void onAxis(String axis, float x, float y) {
                actual[0] = x;
                actual[1] = y;
            }
        });
        bridge.axis("move", 2.0f, -3.0f);
        assertEquals(1.0f, actual[0], 0f);
        assertEquals(-1.0f, actual[1], 0f);
        bridge.axis("move", Float.NaN, Float.POSITIVE_INFINITY);
        assertEquals(0f, actual[0], 0f);
        assertEquals(0f, actual[1], 0f);
    }

    @Test public void bridgeWithoutRuntimeListenerIsSafe() {
        GameInputBridge bridge = new GameInputBridge();
        bridge.action("jump", true);
        bridge.axis("camera", 0.5f, -0.5f);
    }
}
