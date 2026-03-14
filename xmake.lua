add_rules("mode.debug", "mode.release")

target("myapp")
    set_kind("binary")
    add_files("src/main.c")
    add_rules("android.native_app", {
        android_sdk_version = "34",
        android_manifest    = "android/AndroidManifest.xml",
        android_res         = "android/res",
        keystore            = "android/debug.jks",
        keystore_pass       = "android",
        package_name        = "com.example.myapp",
        native_app_glue     = true,
    })
    add_syslinks("android", "log")
    set_languages("c11")
