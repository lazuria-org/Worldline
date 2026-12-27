/* Force VMDeath during method resolution, without relying on thread timing. */
#include "meter.c"

static jint push(JNIEnv *e, jint n) { return JNI_OK; }
static jobject pop(JNIEnv *e, jobject o) { return NULL; }
static jvmtiError release(jvmtiEnv *j, unsigned char *p) { return JVMTI_ERROR_NONE; }

static jvmtiError traces(jvmtiEnv *j, jint depth, jvmtiStackInfo **out, jint *count) {
  static jvmtiFrameInfo frame;
  static jvmtiStackInfo info = {
    .state = JVMTI_THREAD_STATE_RUNNABLE, .frame_buffer = &frame, .frame_count = 1
  };
  *out = &info;
  *count = 1;
  return JVMTI_ERROR_NONE;
}

static jvmtiError shutdown_during_lookup(jvmtiEnv *j, jmethodID id, jclass *owner) {
  finish(j, NULL);
  return JVMTI_ERROR_INVALID_METHODID;
}

int main(void) {
  static const struct JNINativeInterface_ api = {.PushLocalFrame = push, .PopLocalFrame = pop};
  static const struct jvmtiInterface_1_ ti = {
    .GetAllStackTraces = traces, .GetMethodDeclaringClass = shutdown_during_lookup, .Deallocate = release
  };
  jvmtiEnv j = &ti;
  JNIEnv e = &api;
  vm.instructions = vm.misses = (event){-1, EPERM};
  strcpy(vm.output, "shutdown.vm");
  char first[] = "Ltest;.finished()V";
  add(first);
  samples.runnable++;
  sampler(&j, &e, NULL);
  return 0;
}
