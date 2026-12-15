// The importer's interpreter in the app's setup process (Android only):
// libbof3x_python.so. docs/android-install-round.md, wave I1, unit I1-i.
//
// org.bof3x.app.Bof3xSetup's setup process (android:process ":setup", never
// the game's process) loads python.org's libpython3.14.so from the app's
// files folder, then this library, which needs it by its soname, and calls:
//
//   nativeStart(root, paths, pycache, tools, host)  once: CPython started by
//       PyConfig, isolated (no environment variable, no user site), no site
//       import, no signal handler of Python's, UTF-8 mode, home = root,
//       sys.path = paths, sys.pycache_prefix = pycache, so bytecode is
//       written inside the app's own folder and never beside the library;
//       then host.start(tools) of android/python/bof3x_android_host.py.
//   nativeRun(argv, home, sink)  for each command: host.run(argv, home),
//       which is `python tools/importer.py ARGV...`; its exit code. While it
//       runs, what Python writes to sys.stdout and sys.stderr reaches
//       sink.output(stream, bytes) (1 stdout, 2 stderr) as it is written,
//       through this module's _bof3x_android.write. The interpreter is not
//       finalised between commands: CPython does not promise that a second
//       Py_Initialize after Py_Finalize works with extension modules loaded.
//   nativeCancel()  KeyboardInterrupt raised in the command's thread at its
//       next bytecode (PyThreadState_SetAsyncExc), as Ctrl-C on a computer.
//
// Calls come from one Java thread, the setup process's "python" thread
// (Bof3xSetup.Host): Python is started on it and its thread state is its own.
// Between commands that thread does not hold the GIL. This file is not in any
// desktop or Linux build, and the game's libmain.so does not need it or
// libpython: nothing of Python is loaded in the game's process.
#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <android/log.h>
#include <jni.h>

#include <stdlib.h>
#include <string.h>

#include <atomic>

namespace {

constexpr const char *kTag = "bof3x.python";
constexpr const char *kHostClass = "org/bof3x/app/Bof3xSetup$Host";

JavaVM *g_vm = nullptr;
jobject g_sink = nullptr;              // the running command's sink (a global ref), or null
jmethodID g_output = nullptr;          // void output(int stream, byte[] data)
PyObject *g_host = nullptr;            // the host module
PyThreadState *g_main = nullptr;       // the python thread's state while it does not hold the GIL
std::atomic<bool> g_running{false};
std::atomic<unsigned long> g_thread{0};

JNIEnv *Env() {
    JNIEnv *env = nullptr;
    if (g_vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) == JNI_OK) return env;
    // A thread Python started (a thread pool's): attached for good, as a daemon.
    if (g_vm->AttachCurrentThreadAsDaemon(&env, nullptr) != JNI_OK) return nullptr;
    return env;
}

// A Java string as a malloc'd UTF-8 copy (Java's modified UTF-8; our
// arguments and paths hold no NUL and no character outside the BMP that
// matters here). The caller frees it.
char *Utf(JNIEnv *env, jstring s) {
    if (!s) return strdup("");
    const char *c = env->GetStringUTFChars(s, nullptr);
    char *out = strdup(c ? c : "");
    if (c) env->ReleaseStringUTFChars(s, c);
    return out;
}

// A String[] as malloc'd copies; *n is its length. FreeUtfs frees it.
char **Utfs(JNIEnv *env, jobjectArray a, jsize *n) {
    *n = a ? env->GetArrayLength(a) : 0;
    char **out = static_cast<char **>(calloc(static_cast<size_t>(*n) + 1, sizeof(char *)));
    for (jsize i = 0; i < *n; i++) {
        auto s = static_cast<jstring>(env->GetObjectArrayElement(a, i));
        out[i] = Utf(env, s);
        env->DeleteLocalRef(s);
    }
    return out;
}

void FreeUtfs(char **a, jsize n) {
    for (jsize i = 0; i < n; i++) free(a[i]);
    free(a);
}

// _bof3x_android.write(stream, data): to the running command's sink, else to logcat.
PyObject *PyWrite(PyObject *, PyObject *args) {
    int stream = 0;
    Py_buffer b;
    if (!PyArg_ParseTuple(args, "iy*", &stream, &b)) return nullptr;
    JNIEnv *env = Env();
    jobject sink = g_sink;
    if (env && sink) {
        jbyteArray arr = env->NewByteArray(static_cast<jsize>(b.len));
        if (arr) {
            env->SetByteArrayRegion(arr, 0, static_cast<jsize>(b.len), static_cast<const jbyte *>(b.buf));
            env->CallVoidMethod(sink, g_output, stream, arr);
            env->DeleteLocalRef(arr);
        }
        if (env->ExceptionCheck()) {
            env->ExceptionDescribe();
            env->ExceptionClear();
        }
    } else {
        __android_log_print(stream == 2 ? ANDROID_LOG_WARN : ANDROID_LOG_INFO, kTag, "%.*s",
                            static_cast<int>(b.len), static_cast<const char *>(b.buf));
    }
    PyBuffer_Release(&b);
    Py_RETURN_NONE;
}

PyMethodDef kMethods[] = {
    {"write", PyWrite, METH_VARARGS, "write(stream, data): 1 stdout, 2 stderr; to Bof3xSetup's sink"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef kModule = {PyModuleDef_HEAD_INIT, "_bof3x_android", nullptr, -1, kMethods,
                       nullptr, nullptr, nullptr, nullptr};
PyObject *InitModule() { return PyModule_Create(&kModule); }

// Python's error, printed to logcat (stderr is not ours before the host starts).
void LogPyError(const char *what) {
    PyObject *type, *value, *tb;
    PyErr_Fetch(&type, &value, &tb);
    PyErr_NormalizeException(&type, &value, &tb);
    PyObject *s = value ? PyObject_Str(value) : nullptr;
    const char *msg = s ? PyUnicode_AsUTF8(s) : nullptr;
    __android_log_print(ANDROID_LOG_ERROR, kTag, "%s: %s: %s", what,
                        type ? reinterpret_cast<PyTypeObject *>(type)->tp_name : "?", msg ? msg : "?");
    PyErr_Clear();
    Py_XDECREF(s);
    Py_XDECREF(type);
    Py_XDECREF(value);
    Py_XDECREF(tb);
}

PyStatus SetPath(PyConfig *c, char **paths, jsize n) {
    c->module_search_paths_set = 1;
    for (jsize i = 0; i < n; i++) {
        wchar_t *w = Py_DecodeLocale(paths[i], nullptr);
        if (!w) return PyStatus_Error("a path cannot be decoded");
        PyStatus st = PyWideStringList_Append(&c->module_search_paths, w);
        PyMem_RawFree(w);
        if (PyStatus_Exception(st)) return st;
    }
    return PyStatus_Ok();
}

jint Start(const char *root, char **paths, jsize npaths, const char *pycache, const char *tools, const char *host);

// 0, or a code: 2 already started, 3 the interpreter did not start, 4 the host did not start.
jint NativeStart(JNIEnv *env, jclass, jstring jroot, jobjectArray jpaths, jstring jpycache, jstring jtools,
                 jstring jhost) {
    if (g_host) return 2;
    char *root = Utf(env, jroot), *pycache = Utf(env, jpycache), *tools = Utf(env, jtools), *host = Utf(env, jhost);
    jsize npaths = 0;
    char **paths = Utfs(env, jpaths, &npaths);
    jint rc = Start(root, paths, npaths, pycache, tools, host);
    FreeUtfs(paths, npaths);
    free(root);
    free(pycache);
    free(tools);
    free(host);
    return rc;
}

jint Start(const char *root, char **paths, jsize npaths, const char *pycache, const char *tools, const char *host) {
    PyPreConfig pre;
    PyPreConfig_InitIsolatedConfig(&pre);
    pre.utf8_mode = 1;
    PyStatus st = Py_PreInitialize(&pre);
    if (PyStatus_Exception(st)) {
        __android_log_print(ANDROID_LOG_ERROR, kTag, "Py_PreInitialize: %s", st.err_msg ? st.err_msg : "?");
        return 3;
    }
    if (PyImport_AppendInittab("_bof3x_android", InitModule) != 0) return 3;
    PyConfig c;
    PyConfig_InitIsolatedConfig(&c);
    c.site_import = 0;
    c.install_signal_handlers = 0;
    c.write_bytecode = 1;
    c.parse_argv = 0;
    c.user_site_directory = 0;
    const char *argv0[] = {"bof3x-setup"};
    st = PyConfig_SetBytesArgv(&c, 1, const_cast<char *const *>(argv0));
    if (!PyStatus_Exception(st)) st = PyConfig_SetBytesString(&c, &c.program_name, "bof3x-setup");
    if (!PyStatus_Exception(st)) st = PyConfig_SetBytesString(&c, &c.home, root);
    if (!PyStatus_Exception(st)) st = PyConfig_SetBytesString(&c, &c.pycache_prefix, pycache);
    if (!PyStatus_Exception(st)) st = SetPath(&c, paths, npaths);
    if (!PyStatus_Exception(st)) st = Py_InitializeFromConfig(&c);
    PyConfig_Clear(&c);
    if (PyStatus_Exception(st)) {
        __android_log_print(ANDROID_LOG_ERROR, kTag, "Py_InitializeFromConfig: %s: %s", st.func ? st.func : "",
                            st.err_msg ? st.err_msg : "?");
        return 3;
    }
    PyObject *mod = PyImport_ImportModule(host);
    PyObject *r = mod ? PyObject_CallMethod(mod, "start", "s", tools) : nullptr;
    if (!r) {
        LogPyError("the host did not start");
        Py_XDECREF(mod);
        g_main = PyEval_SaveThread();
        return 4;
    }
    Py_DECREF(r);
    g_host = mod;
    __android_log_print(ANDROID_LOG_INFO, kTag, "CPython %s started: home %s, pycache %s", Py_GetVersion(),
                        root, pycache);
    g_main = PyEval_SaveThread();
    return 0;
}

// The command's exit code; 125 when the host itself failed (printed to logcat), 126 when not started.
jint NativeRun(JNIEnv *env, jclass, jobjectArray jargv, jstring jhome, jobject sink) {
    if (!g_host) return 126;
    jsize argc = 0;
    char **argv = Utfs(env, jargv, &argc);
    char *home = Utf(env, jhome);
    PyEval_RestoreThread(g_main);
    g_sink = env->NewGlobalRef(sink);
    g_thread = PyThread_get_thread_ident();
    g_running = true;
    jint rc = 125;
    PyObject *list = PyList_New(0);
    for (jsize i = 0; list && i < argc; i++) {
        PyObject *s = PyUnicode_FromString(argv[i]);
        if (!s || PyList_Append(list, s) != 0) {
            Py_XDECREF(s);
            Py_CLEAR(list);
            break;
        }
        Py_DECREF(s);
    }
    PyObject *r = list ? PyObject_CallMethod(g_host, "run", "Os", list, home) : nullptr;
    if (r) {
        rc = static_cast<jint>(PyLong_AsLong(r));
        if (PyErr_Occurred()) {
            LogPyError("the host's exit code");
            rc = 125;
        }
    } else {
        LogPyError("the host's run");
    }
    Py_XDECREF(r);
    Py_XDECREF(list);
    g_running = false;
    // A cancel that came after the command's last bytecode would stay pending
    // and stop the next command: taken back here.
    PyThreadState_SetAsyncExc(g_thread, nullptr);
    PyErr_Clear();
    jobject old = g_sink;
    g_sink = nullptr;
    env->DeleteGlobalRef(old);
    g_main = PyEval_SaveThread();
    FreeUtfs(argv, argc);
    free(home);
    return rc;
}

void NativeCancel(JNIEnv *, jclass) {
    if (!g_host || !g_running) return;
    PyGILState_STATE s = PyGILState_Ensure();
    if (g_running) {
        int n = PyThreadState_SetAsyncExc(g_thread, PyExc_KeyboardInterrupt);
        __android_log_print(ANDROID_LOG_INFO, kTag, "cancel: KeyboardInterrupt set in %d thread(s)", n);
    }
    PyGILState_Release(s);
}

}  // namespace

extern "C" JNIEXPORT jint JNI_OnLoad(JavaVM *vm, void *) {
    g_vm = vm;
    JNIEnv *env = nullptr;
    if (vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) != JNI_OK) return JNI_ERR;
    jclass host = env->FindClass(kHostClass);
    if (!host) return JNI_ERR;
    static const JNINativeMethod methods[] = {
        {const_cast<char *>("nativeStart"),
         const_cast<char *>("(Ljava/lang/String;[Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)I"),
         reinterpret_cast<void *>(NativeStart)},
        {const_cast<char *>("nativeRun"),
         const_cast<char *>("([Ljava/lang/String;Ljava/lang/String;Lorg/bof3x/app/Bof3xSetup$Sink;)I"),
         reinterpret_cast<void *>(NativeRun)},
        {const_cast<char *>("nativeCancel"), const_cast<char *>("()V"), reinterpret_cast<void *>(NativeCancel)},
    };
    if (env->RegisterNatives(host, methods, 3) != 0) return JNI_ERR;
    jclass sink = env->FindClass("org/bof3x/app/Bof3xSetup$Sink");
    if (!sink) return JNI_ERR;
    g_output = env->GetMethodID(sink, "output", "(I[B)V");
    if (!g_output) return JNI_ERR;
    return JNI_VERSION_1_6;
}
