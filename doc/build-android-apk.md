# 使用 xmake 构建 Android APK（NativeActivity）

## 1. 概述

`android.native_app` 是 xmake 内置规则，用于将 C/C++ 代码打包成可安装的 Android APK。

构建流程：

```
src/main.c
    ↓ NDK clang 编译
libmyapp.so
    ↓ aapt 打包资源 + zipalign 对齐
unsigned.apk
    ↓ apksigner 签名
myapp.apk
```

规则内部自动完成以下工作：
- 将 `set_kind("binary")` 强制改为 `shared`，产出 `.so`
- 注入 `android_native_app_glue.c` 及其 include 路径（`native_app_glue = true` 时）
- 调用 `aapt`、`zipalign`、`apksigner` 完成打包和签名

---

## 2. 环境依赖

### 2.1 JDK 17+

`apksigner` 依赖 JDK，安装方式：

```bash
sudo apt install default-jdk
java -version   # 确认版本 >= 17
```

### 2.2 NDK（通过 xrepo 安装）

```bash
xrepo install ndk
```

安装后路径示例：

```
~/.xmake/packages/n/ndk/29.0/fe030ea7475f4cc9a842d178f78937cc/
```

> NDK 29 起废弃了 `ALooper_pollAll`，请改用 `ALooper_pollOnce`（见第 4 节）。

### 2.3 Android SDK（手动安装）

由于网络限制，推荐手动下载后解压安装。

**下载（国内可访问）：**

```bash
mkdir -p ~/android-sdk-downloads && cd ~/android-sdk-downloads

# platforms/android-34
wget -c --show-progress https://dl.google.com/android/repository/platform-34-ext7_r02.zip

# build-tools/34.0.0
wget -c --show-progress https://dl.google.com/android/repository/build-tools_r34-linux.zip
```

**解压安装：**

```bash
mkdir -p ~/android-sdk/platforms
unzip platform-34-ext7_r02.zip -d ~/android-sdk/platforms/
# 解压后目录名为 android-34，保持不变

mkdir -p ~/android-sdk/build-tools
unzip build-tools_r34-linux.zip -d ~/android-sdk/build-tools/
# 解压后目录名为 android-14，需重命名
mv ~/android-sdk/build-tools/android-14 ~/android-sdk/build-tools/34.0.0
```

**最终目录结构：**

```
~/android-sdk/
├── platforms/
│   └── android-34/
└── build-tools/
    └── 34.0.0/
        ├── aapt
        ├── zipalign
        └── apksigner
```

---

## 3. 项目结构

```
android_demo/
├── xmake.lua
├── src/
│   └── main.c
└── android/
    ├── AndroidManifest.xml
    ├── res/
    │   └── values/
    │       └── strings.xml
    └── debug.jks          ← 构建前用 keytool 生成
```

---

## 4. 关键文件内容

### xmake.lua

```lua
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
```

说明：
- `native_app_glue = true`：xmake 自动从 NDK 注入 `android_native_app_glue.c` 和 include 路径
- `set_kind("binary")` 会被规则内部强制改为 `shared`，最终产出 `libmyapp.so`
- `keystore_pass` 是 keystore 和 key 的密码（生成时设置）

### android/AndroidManifest.xml

```xml
<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android"
    package="com.example.myapp"
    android:versionCode="1"
    android:versionName="1.0">

    <uses-sdk
        android:minSdkVersion="26"
        android:targetSdkVersion="34" />

    <application
        android:label="@string/app_name"
        android:hasCode="false">

        <activity
            android:name="android.app.NativeActivity"
            android:label="@string/app_name"
            android:configChanges="orientation|keyboardHidden|screenSize"
            android:exported="true">

            <!-- 必须与 xmake target 名一致：myapp → libmyapp.so -->
            <meta-data
                android:name="android.app.lib_name"
                android:value="myapp" />

            <intent-filter>
                <action android:name="android.intent.action.MAIN" />
                <category android:name="android.intent.category.LAUNCHER" />
            </intent-filter>
        </activity>
    </application>
</manifest>
```

> `android.app.lib_name` 的值必须与 xmake `target()` 名称一致，系统据此加载 `libmyapp.so`。

### android/res/values/strings.xml

```xml
<?xml version="1.0" encoding="utf-8"?>
<resources>
    <string name="app_name">MyApp</string>
</resources>
```

### src/main.c

```c
#include <android_native_app_glue.h>
#include <android/log.h>
#include <android/native_window.h>

#define LOG_TAG "myapp"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

/* 用纯色填充窗口：R=0x42, G=0x85, B=0xF4 (蓝色) */
static void draw_hello_world(struct android_app *app)
{
    ANativeWindow *window = app->window;
    if (window == NULL) {
        return;
    }

    ANativeWindow_Buffer buffer;
    if (ANativeWindow_lock(window, &buffer, NULL) != 0) {
        return;
    }

    /* 填充背景色 */
    uint32_t *pixels = (uint32_t *)buffer.bits;
    uint32_t color = 0xFF4285F4; /* ARGB: 不透明蓝色 */
    int i;

    for (i = 0; i < buffer.stride * buffer.height; i++) {
        pixels[i] = color;
    }

    ANativeWindow_unlockAndPost(window);
    LOGI("Hello, World!");
}

void android_main(struct android_app *app)
{
    LOGI("android_main: started");

    int initialized = 0;

    while (1) {
        int events;
        struct android_poll_source *source;

        /* NDK 29+ 使用 ALooper_pollOnce，ALooper_pollAll 已废弃 */
        while (ALooper_pollOnce(0, NULL, &events, (void **)&source) >= 0) {
            if (source != NULL) {
                source->process(app, source);
            }
            if (app->destroyRequested != 0) {
                LOGI("android_main: exiting");
                return;
            }
        }

        /* 窗口就绪后绘制一次 */
        if (!initialized && app->window != NULL) {
            draw_hello_world(app);
            initialized = 1;
        }
    }
}
```

---

## 5. 生成签名证书

```bash
cd /home/lubancat/xmake/android_demo

keytool -genkey -v \
    -keystore android/debug.jks \
    -alias androiddebugkey \
    -keyalg RSA -keysize 2048 -validity 10000 \
    -storepass android -keypass android \
    -dname "CN=Android Debug,O=Android,C=US"
```

> 密码 `android` 与 `xmake.lua` 中的 `keystore_pass = "android"` 对应。

---

## 6. 配置与构建

```bash
cd /home/lubancat/xmake/android_demo

# 配置（使用实际安装路径）
xmake f -p android \
    -a arm64-v8a \
    --ndk=/home/lubancat/.xmake/packages/n/ndk/29.0/fe030ea7475f4cc9a842d178f78937cc \
    --android_sdk=/home/lubancat/android-sdk \
    --build_toolver=34.0.0 \
    --ndk_sdkver=34

# 编译 + 自动打包 APK
xmake
```

构建产物：

```
build/android/arm64-v8a/release/myapp.apk
build/android/arm64-v8a/release/myapp.apk.idsig
build/android/arm64-v8a/release/libmyapp.so
```

---

## 7. 安装与调试

```bash
# 方式一：通过 xmake 安装（需要 adb 已连接设备）
xmake install

# 方式二：直接用 adb 安装
adb install build/android/arm64-v8a/release/myapp.apk

# 查看应用日志
adb logcat -s myapp
```

---

## 8. 常见问题

### ALooper_pollAll 编译报错

NDK 29 将 `ALooper_pollAll` 标记为废弃，编译时会报错：

```
error: 'ALooper_pollAll' is deprecated
```

**解决方法**：将所有 `ALooper_pollAll(...)` 替换为 `ALooper_pollOnce(...)`，两者参数和返回值相同。

### SDK 网络下载失败

`sdkmanager` 在国内网络环境下经常超时。推荐手动下载（见第 2.3 节）。

注意 `build-tools_r34-linux.zip` 解压后目录名为 `android-14`，必须手动重命名为 `34.0.0`，否则 xmake 找不到工具链：

```bash
mv ~/android-sdk/build-tools/android-14 ~/android-sdk/build-tools/34.0.0
```

### xmake 配置后找不到 aapt/apksigner

确认 `build-tools/34.0.0/` 目录下存在这些可执行文件：

```bash
ls ~/android-sdk/build-tools/34.0.0/{aapt,zipalign,apksigner}
```

如果缺失，说明解压不完整或目录名不对。

---

## 参考

- xmake android 规则源码：`~/.local/share/xmake/rules/platform/android/`
  - `xmake.lua` — 规则定义和完整参数列表
  - `load.lua` — native_app_glue 注入 + kind 改写
  - `package.lua` — APK 打包流程（aapt/zipalign/apksigner）
- [xmake 官方文档](https://xmake.io)
- [Android NativeActivity 文档](https://developer.android.com/reference/android/app/NativeActivity)
