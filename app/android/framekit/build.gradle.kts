plugins {
    alias(libs.plugins.kotlin.jvm)
    alias(libs.plugins.kotlin.serialization)
}

kotlin {
    compilerOptions { jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17 }
}

java {
    sourceCompatibility = JavaVersion.VERSION_17
    targetCompatibility = JavaVersion.VERSION_17
}

dependencies {
    api(libs.coroutines.core)
    api(libs.serialization.json)
    api(libs.okhttp)
    implementation(libs.zxing)
    testImplementation(libs.junit)
    testImplementation(libs.coroutines.test)
}

tasks.test {
    val shared = rootDir.resolve("../shared")
    inputs.dir(shared)
    inputs.dir(rootDir.resolve("../../docs/test-vectors"))
    inputs.files(fileTree("../../fake-frame") { include("*.py") })
    maxParallelForks = 4
    systemProperty("shared", shared.path)
}
