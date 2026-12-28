package com.siwadroid;

import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;

import java.util.Locale;

/** Physical Android gamepad mapper. Events are normalised; no guest runtime is implied. */
public final class AndroidController {
    private final GameInputBridge bridge;

    public AndroidController(GameInputBridge bridge) { this.bridge = bridge; }

    public boolean dispatchKey(KeyEvent event) {
        if (!isGamepad(event.getDevice())) return false;
        String action = keyAction(event.getKeyCode());
        if (action == null) return false;
        bridge.action(action, event.getAction() == KeyEvent.ACTION_DOWN);
        return true;
    }

    public boolean dispatchMotion(MotionEvent event) {
        if (!isGamepad(event.getDevice())) return false;
        if ((event.getSource() & (InputDevice.SOURCE_JOYSTICK | InputDevice.SOURCE_GAMEPAD)) == 0) return false;
        float lx = axis(event, MotionEvent.AXIS_X);
        float ly = axis(event, MotionEvent.AXIS_Y);
        float rx = axis(event, MotionEvent.AXIS_Z);
        float ry = axis(event, MotionEvent.AXIS_RZ);
        bridge.axis("move", lx, ly);
        bridge.axis("camera", rx, ry);
        float lt = trigger(event, MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_BRAKE);
        float rt = trigger(event, MotionEvent.AXIS_RTRIGGER, MotionEvent.AXIS_GAS);
        bridge.axis("triggers", lt, rt);
        return true;
    }

    public static boolean isGamepad(InputDevice device) {
        return device != null && (device.getSources() & (InputDevice.SOURCE_GAMEPAD | InputDevice.SOURCE_JOYSTICK)) != 0;
    }

    private static float axis(MotionEvent event, int axis) {
        float value = event.getAxisValue(axis);
        return Math.abs(value) < 0.12f ? 0f : clamp(value, -1f, 1f);
    }

    private static float trigger(MotionEvent event, int primary, int fallback) {
        float value = event.getAxisValue(primary);
        if (value == 0f) value = event.getAxisValue(fallback);
        return clamp(value, 0f, 1f);
    }

    private static String keyAction(int code) {
        switch (code) {
            case KeyEvent.KEYCODE_BUTTON_A: return "jump";
            case KeyEvent.KEYCODE_BUTTON_B: return "dodge";
            case KeyEvent.KEYCODE_BUTTON_X: return "interact";
            case KeyEvent.KEYCODE_BUTTON_Y: return "special";
            case KeyEvent.KEYCODE_BUTTON_L1: return "aim";
            case KeyEvent.KEYCODE_BUTTON_R1: return "attack";
            case KeyEvent.KEYCODE_BUTTON_L2: return "left_trigger";
            case KeyEvent.KEYCODE_BUTTON_R2: return "right_trigger";
            case KeyEvent.KEYCODE_BUTTON_START: return "pause";
            case KeyEvent.KEYCODE_BUTTON_SELECT: return "map";
            case KeyEvent.KEYCODE_BUTTON_THUMBL: return "sprint";
            case KeyEvent.KEYCODE_BUTTON_THUMBR: return "lock_on";
            case KeyEvent.KEYCODE_DPAD_UP: return "dpad_up";
            case KeyEvent.KEYCODE_DPAD_DOWN: return "dpad_down";
            case KeyEvent.KEYCODE_DPAD_LEFT: return "dpad_left";
            case KeyEvent.KEYCODE_DPAD_RIGHT: return "dpad_right";
            default: return null;
        }
    }

    private static float clamp(float v, float min, float max) {
        if (Float.isNaN(v) || Float.isInfinite(v)) return 0f;
        return Math.max(min, Math.min(max, v));
    }
}
