import java.nio.ByteBuffer
import java.nio.ByteOrder



plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}


val generateSiwaMeshAsset by tasks.registering {
    val output = layout.buildDirectory.file("generated/siwamesh/assets/demo.sdm")
    outputs.file(output)
    doLast {
        val vertices = listOf(
            floatArrayOf(-0.65f,-0.45f,0f,0f,0f,1f,0f,1f),
            floatArrayOf(0.65f,-0.45f,0f,0f,0f,1f,1f,1f),
            floatArrayOf(0.65f,0.45f,0f,0f,0f,1f,1f,0f),
            floatArrayOf(-0.65f,0.45f,0f,0f,0f,1f,0f,0f)
        )
        val indices = intArrayOf(0,1,2,0,2,3)
        val buffer = ByteBuffer.allocate(16 + vertices.size * 32 + indices.size * 4)
            .order(ByteOrder.LITTLE_ENDIAN)
        buffer.put(byteArrayOf(0x53,0x44,0x4d,0x31))
        buffer.putShort(1.toShort())
        buffer.putShort(0.toShort())
        buffer.putInt(vertices.size)
        buffer.putInt(indices.size)
        vertices.forEach { vertex -> vertex.forEach { buffer.putFloat(it) } }
        indices.forEach { buffer.putInt(it) }
        val file = output.get().asFile
        file.parentFile.mkdirs()
        file.writeBytes(buffer.array())
    }
}

android {
    namespace = "com.siwadroid.nativeapp"
    compileSdk = 35

    defaultConfig {
        applicationId = "com.siwadroid.nativeapp"
        minSdk = 29
        targetSdk = 35
        versionCode = 1
        versionName = "0.1.0-native-prototype"

        ndk {
            abiFilters += listOf("arm64-v8a")
        }

        externalNativeBuild {
            cmake {
                cppFlags += listOf("-std=c++20", "-Wall", "-Wextra", "-Wpedantic", "-Werror")
                arguments += listOf("-DANDROID_STL=c++_shared")
            }
        }
    }

    sourceSets.getByName("main").assets.srcDir(layout.buildDirectory.dir("generated/siwamesh/assets"))

    buildFeatures {
        prefab = true
    }

    externalNativeBuild {
        cmake {
            path = file("../native/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions {
        jvmTarget = "17"
    }

    packaging {
        jniLibs {
            useLegacyPackaging = false
        }
    }
}

tasks.named("preBuild").configure { dependsOn(generateSiwaMeshAsset) }

dependencies {
    implementation("androidx.games:games-activity:4.4.2")
    // GameActivity's public type hierarchy exposes these AndroidX supertypes
    // to Kotlin consumers; declare them directly for a reliable compile classpath.
    implementation("androidx.appcompat:appcompat:1.7.0")
    implementation("androidx.core:core:1.15.0")
}
