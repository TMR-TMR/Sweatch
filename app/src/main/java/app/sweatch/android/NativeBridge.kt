package app.sweatch.android

class NativeBridge {
    external fun initialize(): Boolean
    external fun getStatus(): String
    external fun start(): Boolean
    external fun stop()

    companion object {
        init { System.loadLibrary("sweatch_jni") }
    }
}
