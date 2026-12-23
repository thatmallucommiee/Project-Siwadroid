package com.siwadroid.nativeapp

import com.google.androidgamesdk.GameActivity

/**
 * Minimal native-game Activity. GameActivity owns the native surface,
 * lifecycle and input event bridge; the engine loop runs in android_main.
 */
class MainActivity : GameActivity()
