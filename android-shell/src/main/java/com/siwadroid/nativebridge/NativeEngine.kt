package com.siwadroid.nativebridge

/**
 * JNI boundary for the native ARM64 engine.
 *
 * This API intentionally contains no Windows executable, compatibility
 * runtime, container, or remote-streaming concepts.
 */
class NativeEngine {
    companion object {
        init {
            System.loadLibrary("siwadroid_native")
        }
    }

    external fun nativeCreate(): Boolean
    external fun nativeSetSurfaceSize(width: Int, height: Int)
    external fun nativeStart(): Boolean
    external fun nativeRenderFrame()
    external fun nativeStop()
    external fun nativeDestroy()
}
