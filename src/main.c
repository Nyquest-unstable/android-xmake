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
