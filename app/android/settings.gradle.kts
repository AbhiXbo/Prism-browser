import java.io.File
import java.util.Properties

pluginManagement {
    val flutterSdkPath = run {
        val properties = Properties()
        val localPropertiesFile = file("local.properties")
        require(localPropertiesFile.exists()) {
            "local.properties not found at ${localPropertiesFile.absolutePath}"
        }
        localPropertiesFile.inputStream().use { properties.load(it) }
        val sdkPath = properties.getProperty("flutter.sdk")
        require(!sdkPath.isNullOrBlank()) {
            "flutter.sdk not set in local.properties"
        }
        sdkPath
    }

    includeBuild("$flutterSdkPath/packages/flutter_tools/gradle")

    repositories {
        google()
        mavenCentral()
        gradlePluginPortal()
    }
}

plugins {
    id("dev.flutter.flutter-plugin-loader") version "1.0.0"
    id("com.android.application") version "8.7.3" apply false
    id("org.jetbrains.kotlin.android") version "2.1.0" apply false
}

rootProject.name = "prism_studio_android"
include(":app")
