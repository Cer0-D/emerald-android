/*
 * Updates: the bridge between Updater.java, which checks GitHub, downloads
 * and installs, and the bottom screen's window (3ds_bottom_update.inc),
 * which shows it and takes the player's choice. Java sets the state from its
 * own threads; the game thread reads it each frame.
 */
#include <jni.h>
#include <pthread.h>
#include <string.h>

#include "android_update.h"

static pthread_mutex_t sLock = PTHREAD_MUTEX_INITIALIZER;
static CtrUpdateView sView;
static JavaVM *sVm;
static jclass sClass;
static jmethodID sCheckNow, sChoose;

static void CopyString(JNIEnv *env, jstring from, char *to, size_t size)
{
    const char *s;

    to[0] = '\0';
    if (from == NULL)
        return;
    s = (*env)->GetStringUTFChars(env, from, NULL);
    if (s == NULL)
        return;
    strncpy(to, s, size - 1);
    to[size - 1] = '\0';
    (*env)->ReleaseStringUTFChars(env, from, s);
}

static void JNICALL NativeState(JNIEnv *env, jclass cls, jint state, jint detail, jlong done, jlong total,
                                jstring version, jstring current)
{
    (void)cls;
    pthread_mutex_lock(&sLock);
    sView.state = state;
    sView.detail = detail;
    sView.done = done;
    sView.total = total;
    CopyString(env, version, sView.version, sizeof(sView.version));
    CopyString(env, current, sView.current, sizeof(sView.current));
    sView.serial++;
    pthread_mutex_unlock(&sLock);
}

bool CtrUpdate_Get(CtrUpdateView *view)
{
    pthread_mutex_lock(&sLock);
    *view = sView;
    pthread_mutex_unlock(&sLock);
    return view->state != CTR_UPDATE_NONE;
}

static JNIEnv *Env(void)
{
    JNIEnv *env = NULL;

    if (sVm == NULL)
        return NULL;
    if ((*sVm)->GetEnv(sVm, (void **)&env, JNI_VERSION_1_6) == JNI_OK)
        return env;
    /* The game thread, attached once and for good (as android_uds.c's). */
    if ((*sVm)->AttachCurrentThread(sVm, &env, NULL) != JNI_OK)
        return NULL;
    return env;
}

static void Call(jmethodID method, int argument, bool withArgument)
{
    JNIEnv *env = Env();

    if (env == NULL || method == NULL)
        return;
    if (withArgument)
        (*env)->CallStaticVoidMethod(env, sClass, method, (jint)argument);
    else
        (*env)->CallStaticVoidMethod(env, sClass, method);
    if ((*env)->ExceptionCheck(env))
    {
        (*env)->ExceptionDescribe(env);
        (*env)->ExceptionClear(env);
    }
}

void CtrUpdate_CheckNow(void)
{
    Call(sCheckNow, 0, false);
}

void CtrUpdate_Choose(int choice)
{
    /* A no closes the window at once; Java's own word follows. */
    if (choice != CTR_UPDATE_CHOOSE_YES)
    {
        pthread_mutex_lock(&sLock);
        if (sView.state != CTR_UPDATE_DOWNLOADING)
        {
            sView.state = CTR_UPDATE_NONE;
            sView.serial++;
        }
        pthread_mutex_unlock(&sLock);
    }
    Call(sChoose, choice, true);
}

/* From android_main.c's JNI_OnLoad. */
jint AndroidUpdate_OnLoad(JavaVM *vm, JNIEnv *env)
{
    static const JNINativeMethod methods[] = {
        {"nativeState", "(IIJJLjava/lang/String;Ljava/lang/String;)V", (void *)NativeState},
    };
    jclass cls = (*env)->FindClass(env, "com/cer0/emerald/Updater");

    if (cls == NULL)
        return JNI_ERR;
    sVm = vm;
    sClass = (*env)->NewGlobalRef(env, cls);
    (*env)->DeleteLocalRef(env, cls);
    if ((*env)->RegisterNatives(env, sClass, methods, 1) != 0)
        return JNI_ERR;
    sCheckNow = (*env)->GetStaticMethodID(env, sClass, "checkNow", "()V");
    sChoose = (*env)->GetStaticMethodID(env, sClass, "choose", "(I)V");
    return sCheckNow && sChoose ? JNI_VERSION_1_6 : JNI_ERR;
}
