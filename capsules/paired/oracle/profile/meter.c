/* Linux HotSpot profiler. All counters and buffers die with this JVM.
 * No Java references or method IDs survive a sample. Callbacks never write a trace. */
#define _GNU_SOURCE
#include <jvmti.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <linux/perf_event.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#define N 4096
typedef struct { char name[384]; uint64_t count; } method;
typedef struct { int fd, error; } event;
static struct {
  bool lab, sampled;
  char output[4096];
  uint64_t start, period;
  atomic_bool stop;
  atomic_ulong gc_start, gc_ns, collections, starts, ends, allocations, bytes, waits, wait_ns;
  event instructions, misses;
} vm;
static struct {
  method table[N];
  uint64_t rounds, runnable, blocked, peak, lost, failed;
} samples;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static _Thread_local uint64_t blocked_at;

static uint64_t now(void) {
  struct timespec ts;
  return clock_gettime(CLOCK_MONOTONIC, &ts) ? 0 : (uint64_t)ts.tv_sec * 1000000000 + (uint64_t)ts.tv_nsec;
}
static event counter(uint64_t id) {
  struct perf_event_attr a = {0};
  a.size = sizeof a;
  a.type = PERF_TYPE_HARDWARE;
  a.config = id;
  a.inherit = 1;
  a.exclude_kernel = a.exclude_hv = 1;
  a.read_format = PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;
  int fd = (int)syscall(SYS_perf_event_open, &a, 0, -1, -1, PERF_FLAG_FD_CLOEXEC);
  return (event){fd, fd < 0 ? errno : 0};
}
static void read_event(FILE *out, const char *name, event e) {
  uint64_t v[3] = {0};
  if (e.fd >= 0) {
    if (read(e.fd, v, sizeof v) != sizeof v || v[2] == 0) e.error = EIO;
    close(e.fd);
  }
  if (e.error) fprintf(out, "%s unavailable %d\n", name, e.error);
  else fprintf(out, "%s %"PRIu64" %"PRIu64" %"PRIu64"\n", name, v[0], v[1], v[2]);
}
static void JNICALL started(jvmtiEnv *j, JNIEnv *e, jthread t) { vm.starts++; }
static void JNICALL ended(jvmtiEnv *j, JNIEnv *e, jthread t) { vm.ends++; }
static void JNICALL gc_begin(jvmtiEnv *j) { vm.gc_start = now(); }
static void JNICALL gc_end(jvmtiEnv *j) {
  uint64_t t = atomic_exchange(&vm.gc_start, 0);
  if (t) { vm.gc_ns += now() - t; vm.collections++; }
}
static void JNICALL waiting(jvmtiEnv *j, JNIEnv *e, jthread t, jobject o) { blocked_at = now(); }
static void JNICALL acquired(jvmtiEnv *j, JNIEnv *e, jthread t, jobject o) {
  if (blocked_at) { vm.wait_ns += now() - blocked_at; vm.waits++; blocked_at = 0; }
}
static void JNICALL allocation(jvmtiEnv *j, JNIEnv *e, jthread t, jobject o, jclass c, jlong size) {
  vm.allocations++;
  vm.bytes += (unsigned long)size;
}
static void add(char *s) {
  uint32_t key = 0;
  for (char *p = s; *p; ++p) {
    if ((unsigned char)*p <= 32) *p = '_';
    key = key * 31U + (unsigned char)*p;
  }
  for (unsigned i = 0; i < N; ++i) {
    method *m = &samples.table[(key+i) % N];
    if (!m->count) strcpy(m->name, s);
    if (!strcmp(m->name, s)) { ++m->count; return; }
  }
  samples.lost++;
}
static bool capture(jvmtiEnv *j, JNIEnv *e, jmethodID id, char *text, size_t capacity) {
  jclass type = NULL;
  char *owner = NULL, *name = NULL, *desc = NULL;
  int n = 0;
  if (!(*j)->GetMethodDeclaringClass(j, id, &type) &&
      !(*j)->GetClassSignature(j, type, &owner, NULL) &&
      !(*j)->GetMethodName(j, id, &name, &desc, NULL)) {
    n = snprintf(text, capacity, "%s.%s%s", owner, name, desc);
  }
  if (type) (*e)->DeleteLocalRef(e, type);
  if (owner) (*j)->Deallocate(j, (unsigned char *)owner);
  if (name) (*j)->Deallocate(j, (unsigned char *)name);
  if (desc) (*j)->Deallocate(j, (unsigned char *)desc);
  return n > 0 && (size_t)n < capacity;
}
static void JNICALL sampler(jvmtiEnv *j, JNIEnv *e, void *arg) {
  const struct timespec pause = {0, (long)vm.period};
  while (!atomic_load(&vm.stop)) {
    nanosleep(&pause, NULL);
    if (atomic_load(&vm.stop)) break;
    jvmtiStackInfo *info = NULL;
    jint n = 0;
    if ((*e)->PushLocalFrame(e, 64)) return;
    jvmtiError rc = (*j)->GetAllStackTraces(j, 1, &info, &n);
    pthread_mutex_lock(&lock);
    if (rc) samples.failed++;
    else {
      samples.rounds++;
      if ((uint64_t)n > samples.peak) samples.peak = (uint64_t)n;
      for (jint i = 0; i < n && !atomic_load(&vm.stop); ++i) {
        if (info[i].state & JVMTI_THREAD_STATE_BLOCKED_ON_MONITOR_ENTER) samples.blocked++;
        if (!(info[i].state & JVMTI_THREAD_STATE_RUNNABLE) || !info[i].frame_count) continue;
        /* Resolve outside the lock. VMDeath must see the count and its outcome together. */
        char text[sizeof samples.table[0].name];
        pthread_mutex_unlock(&lock);
        bool named = capture(j, e, info[i].frame_buffer[0].method, text, sizeof text);
        pthread_mutex_lock(&lock);
        if (atomic_load(&vm.stop)) break;
        samples.runnable++;
        if (named) add(text); else samples.lost++;
      }
    }
    pthread_mutex_unlock(&lock);
    if (info) (*j)->Deallocate(j, (unsigned char *)info);
    (*e)->PopLocalFrame(e, NULL);
  }
}
static void JNICALL init(jvmtiEnv *j, JNIEnv *e, jthread main_thread) {
  jclass type = (*e)->FindClass(e, "java/lang/Thread");
  if (!type) return;
  jmethodID make = (*e)->GetMethodID(e, type, "<init>", "()V");
  if (!make) return;
  jobject thread = (*e)->NewObject(e, type, make);
  if (thread) (*j)->RunAgentThread(j, thread, sampler, NULL, JVMTI_THREAD_NORM_PRIORITY);
}
static int by_count(const void *a, const void *b) {
  const method *x = a, *y = b;
  return (y->count > x->count) - (y->count < x->count);
}
static void JNICALL finish(jvmtiEnv *j, JNIEnv *e) {
  atomic_store(&vm.stop, true);
  FILE *out = fopen(vm.output, "wx");
  if (!out) { perror("Worldline profile"); return; }
  fprintf(out, "mode %s\nwall_ns %"PRIu64"\ninterval_ns %"PRIu64"\n", vm.lab ? "lab" : "observe", now()-vm.start, vm.period);
  read_event(out, "instructions", vm.instructions);
  read_event(out, "cache_misses", vm.misses);
  fprintf(out, "gc %lu %lu\nthreads %lu %lu\n", (unsigned long)vm.collections, (unsigned long)vm.gc_ns,
          (unsigned long)vm.starts, (unsigned long)vm.ends);
  if (vm.lab) {
    fprintf(out, "contended %lu %lu\n", (unsigned long)vm.waits, (unsigned long)vm.wait_ns);
    fprintf(out, "alloc %s %lu %lu\n", vm.sampled ? "sampled" : "vm_only",
            (unsigned long)vm.allocations, (unsigned long)vm.bytes);
  }
  pthread_mutex_lock(&lock);
  fprintf(out, "samples %"PRIu64" %"PRIu64" %"PRIu64" %"PRIu64" %"PRIu64" %"PRIu64"\n",
          samples.rounds, samples.runnable, samples.peak, samples.blocked, samples.lost, samples.failed);
  qsort(samples.table, N, sizeof(method), by_count);
  for (unsigned i = 0; i < N && samples.table[i].count; ++i)
    fprintf(out, "method %"PRIu64" %s\n", samples.table[i].count, samples.table[i].name);
  pthread_mutex_unlock(&lock);
  fputs("end\n", out);
  int failed = ferror(out);
  if (fclose(out) || failed) { unlink(vm.output); perror("Worldline profile write"); }
}
JNIEXPORT jint JNICALL Agent_OnLoad(JavaVM *runtime, char *option, void *reserved) {
  if (getenv("WL_METER_PARENT") && atoi(getenv("WL_METER_PARENT")) == getpid()) return JNI_OK;
  if (!option || (strcmp(option,"lab") && strcmp(option,"observe"))) return JNI_ERR;
  const char *root = getenv("WL_METER");
  if (!root || root[0] != '/' || strlen(root) > sizeof vm.output - 16) return JNI_ERR;
  snprintf(vm.output, sizeof vm.output, "%s/vm", root);
  if (access(vm.output, F_OK) == 0) return JNI_ERR;
  vm.lab = !strcmp(option, "lab");
  vm.start = now();
  vm.period = vm.lab ? 5000000 : 25000000;
  jvmtiEnv *j = NULL;
  if ((*runtime)->GetEnv(runtime, (void **)&j, JVMTI_VERSION_1_2) != JNI_OK) return JNI_ERR;
  jvmtiCapabilities possible = {0}, caps = {0};
  if ((*j)->GetPotentialCapabilities(j, &possible)) return JNI_ERR;
  caps.can_generate_garbage_collection_events = 1;
  if (vm.lab) {
    caps.can_generate_monitor_events = 1;
    vm.sampled = possible.can_generate_sampled_object_alloc_events;
    if (vm.sampled) caps.can_generate_sampled_object_alloc_events = 1;
    else caps.can_generate_vm_object_alloc_events = 1;
  }
  if ((*j)->AddCapabilities(j, &caps)) return JNI_ERR;
  jvmtiEventCallbacks cb = {0};
  cb.VMInit = init;
  cb.VMDeath = finish;
  cb.ThreadStart = started;
  cb.ThreadEnd = ended;
  cb.GarbageCollectionStart = gc_begin;
  cb.GarbageCollectionFinish = gc_end;
  cb.MonitorContendedEnter = waiting;
  cb.MonitorContendedEntered = acquired;
  cb.VMObjectAlloc = cb.SampledObjectAlloc = allocation;
  if ((*j)->SetEventCallbacks(j, &cb, sizeof cb)) return JNI_ERR;
#define ON(id) if ((*j)->SetEventNotificationMode(j, JVMTI_ENABLE, JVMTI_EVENT_##id, NULL)) return JNI_ERR
  ON(VM_INIT);
  ON(VM_DEATH);
  ON(THREAD_START);
  ON(THREAD_END);
  ON(GARBAGE_COLLECTION_START);
  ON(GARBAGE_COLLECTION_FINISH);
  if (vm.lab) {
    ON(MONITOR_CONTENDED_ENTER);
    ON(MONITOR_CONTENDED_ENTERED);
    if (vm.sampled) {
      if ((*j)->SetHeapSamplingInterval(j, 131072)) return JNI_ERR;
      ON(SAMPLED_OBJECT_ALLOC);
    } else { ON(VM_OBJECT_ALLOC); }
  }
  vm.instructions = counter(PERF_COUNT_HW_INSTRUCTIONS);
  vm.misses = counter(PERF_COUNT_HW_CACHE_MISSES);
  return JNI_OK;
}
