#include <jni.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <android/log.h>

#define TAG "techDE-QEMU"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

typedef void (*qemu_init_fn)(int, char **, char **);
typedef void (*qemu_loop_fn)(void);
typedef void (*qemu_cleanup_fn)(void);
typedef void (*qemu_shutdown_fn)(int);

static pthread_mutex_t qemu_mutex = PTHREAD_MUTEX_INITIALIZER;
static void *qemu_handle = NULL;
static int qemu_running = 0;

JNIEXPORT jstring JNICALL
Java_com_techdesktop_preview_QemuNative_run(JNIEnv *env, jobject thiz, jstring library_path, jstring storage_dir, jstring base_dir, jobjectArray arguments) {
    const char *path = (*env)->GetStringUTFChars(env, library_path, NULL);
    if (path == NULL) return (*env)->NewStringUTF(env, "Could not read QEMU library path.");

    const char *storage = (*env)->GetStringUTFChars(env, storage_dir, NULL);
    const char *base = (*env)->GetStringUTFChars(env, base_dir, NULL);
    jsize count = (*env)->GetArrayLength(env, arguments);
    char **argv = calloc((size_t) count + 1, sizeof(char *));
    if (argv == NULL) {
        (*env)->ReleaseStringUTFChars(env, library_path, path);
        if (storage) (*env)->ReleaseStringUTFChars(env, storage_dir, storage);
        if (base) (*env)->ReleaseStringUTFChars(env, base_dir, base);
        return (*env)->NewStringUTF(env, "Out of memory preparing QEMU arguments.");
    }

    for (jsize i = 0; i < count; ++i) {
        jstring value = (jstring) (*env)->GetObjectArrayElement(env, arguments, i);
        const char *utf = (*env)->GetStringUTFChars(env, value, NULL);
        argv[i] = strdup(utf ? utf : "");
        if (utf) (*env)->ReleaseStringUTFChars(env, value, utf);
        (*env)->DeleteLocalRef(env, value);
        if (argv[i] == NULL) {
            for (jsize j = 0; j < i; ++j) free(argv[j]);
            free(argv);
            (*env)->ReleaseStringUTFChars(env, library_path, path);
            if (storage) (*env)->ReleaseStringUTFChars(env, storage_dir, storage);
            if (base) (*env)->ReleaseStringUTFChars(env, base_dir, base);
            return (*env)->NewStringUTF(env, "Out of memory copying QEMU arguments.");
        }
    }

    pthread_mutex_lock(&qemu_mutex);
    if (qemu_running) {
        pthread_mutex_unlock(&qemu_mutex);
        for (jsize i = 0; i < count; ++i) free(argv[i]);
        free(argv);
        (*env)->ReleaseStringUTFChars(env, library_path, path);
        if (storage) (*env)->ReleaseStringUTFChars(env, storage_dir, storage);
        if (base) (*env)->ReleaseStringUTFChars(env, base_dir, base);
        return (*env)->NewStringUTF(env, "QEMU is already running.");
    }
    void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (handle == NULL) {
        const char *error = dlerror();
        char message[1024];
        snprintf(message, sizeof(message), "Could not load QEMU runtime: %s", error ? error : "unknown linker error");
        pthread_mutex_unlock(&qemu_mutex);
        for (jsize i = 0; i < count; ++i) free(argv[i]);
        free(argv);
        (*env)->ReleaseStringUTFChars(env, library_path, path);
        if (storage) (*env)->ReleaseStringUTFChars(env, storage_dir, storage);
        if (base) (*env)->ReleaseStringUTFChars(env, base_dir, base);
        LOGE("%s", message);
        return (*env)->NewStringUTF(env, message);
    }

    qemu_init_fn init = (qemu_init_fn) dlsym(handle, "qemu_init");
    qemu_loop_fn main_loop = (qemu_loop_fn) dlsym(handle, "qemu_main_loop");
    qemu_cleanup_fn cleanup = (qemu_cleanup_fn) dlsym(handle, "qemu_cleanup");
    if (init == NULL || main_loop == NULL || cleanup == NULL) {
        const char *error = dlerror();
        char message[1024];
        snprintf(message, sizeof(message), "QEMU library is missing qemu_init/qemu_main_loop/qemu_cleanup: %s", error ? error : "symbol not found");
        dlclose(handle);
        pthread_mutex_unlock(&qemu_mutex);
        for (jsize i = 0; i < count; ++i) free(argv[i]);
        free(argv);
        (*env)->ReleaseStringUTFChars(env, library_path, path);
        if (storage) (*env)->ReleaseStringUTFChars(env, storage_dir, storage);
        if (base) (*env)->ReleaseStringUTFChars(env, base_dir, base);
        LOGE("%s", message);
        return (*env)->NewStringUTF(env, message);
    }

    typedef void (*set_jni_fn)(JNIEnv *, jobject, jclass, const char *, const char *);
    set_jni_fn set_jni = (set_jni_fn) dlsym(handle, "set_jni");
    if (set_jni != NULL) set_jni(env, thiz, (*env)->GetObjectClass(env, thiz), storage, base);

    qemu_handle = handle;
    qemu_running = 1;
    pthread_mutex_unlock(&qemu_mutex);

    (*env)->ReleaseStringUTFChars(env, library_path, path);
    if (storage) (*env)->ReleaseStringUTFChars(env, storage_dir, storage);
    if (base) (*env)->ReleaseStringUTFChars(env, base_dir, base);
    init((int) count, argv, NULL);
    main_loop();
    cleanup();

    pthread_mutex_lock(&qemu_mutex);
    qemu_running = 0;
    qemu_handle = NULL;
    dlclose(handle);
    pthread_mutex_unlock(&qemu_mutex);

    for (jsize i = 0; i < count; ++i) free(argv[i]);
    free(argv);
    return (*env)->NewStringUTF(env, "QEMU stopped.");
}

JNIEXPORT jstring JNICALL
Java_com_techdesktop_preview_QemuNative_stop(JNIEnv *env, jobject thiz) {
    (void) thiz;
    pthread_mutex_lock(&qemu_mutex);
    if (!qemu_running || qemu_handle == NULL) {
        pthread_mutex_unlock(&qemu_mutex);
        return (*env)->NewStringUTF(env, "QEMU is not running.");
    }
    qemu_shutdown_fn shutdown = (qemu_shutdown_fn) dlsym(qemu_handle, "qemu_system_shutdown_request");
    if (shutdown == NULL) {
        pthread_mutex_unlock(&qemu_mutex);
        return (*env)->NewStringUTF(env, "This QEMU build does not export its shutdown hook.");
    }
    shutdown(3);
    pthread_mutex_unlock(&qemu_mutex);
    return (*env)->NewStringUTF(env, "Shutdown requested.");
}
