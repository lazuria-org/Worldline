/* Local adapter for paired's fixed JSON rows and the two probe streams. */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned long long number;
#define MAX 262144U
#define ROUND_LIMIT 12U
#define BOUND 1000000000000000ULL
typedef struct { number time[4], rss[4]; } pair;
typedef struct { number *ns, sum, bytes; unsigned n; int unknown; } phase;
typedef struct { number low, high; } envelope;
static struct {
  envelope ticks[2][MAX];
  number off[2][2*ROUND_LIMIT], on[2][2*ROUND_LIMIT];
  number times[3][MAX];
  char trace[65], input[65], expected[65], mode[16];
  unsigned ticks_expected, chunk_count;
  int server, lab;
  FILE *values;
} run;
static const char *side[] = {"original","loader"};
static const char *slot[] = {"a1","b1","b2","a2"};
static const char *phase_name[] = {"tick","chunk","frame"};

static void require(int ok, const char *why) {
  if (!ok) { fprintf(stderr, "profile unresolved: %s\n", why); exit(2); }
}
static FILE *open_file(const char *path, const char *mode) {
  FILE *f = fopen(path, mode);
  require(f != NULL, path);
  return f;
}
static void close_file(FILE *f) {
  int failed = ferror(f);
  require(!fclose(f) && !failed, "I/O failure");
}
static int compare(const void *a, const void *b) {
  number x = *(const number *)a, y = *(const number *)b;
  return (x > y) - (x < y);
}
static number parse(const char *s) {
  char *end;
  errno = 0;
  unsigned long long n = strtoull(s, &end, 10);
  require(!errno && *s >= '0' && *s <= '9' && !*end && n <= BOUND, "invalid counter");
  return n;
}
static void measure(int s, const char *key, number x) {
  require(x <= BOUND, "measurement out of range");
  fprintf(run.values, "%s\t%s\t%llu\n", side[s], key, x);
}
static pair agreement(unsigned r, const char *tag) {
  char path[80], script[65], a[65], b[65];
  snprintf(path, sizeof path, "%u-%s/pair.json", r, tag);
  FILE *f = open_file(path, "r");
  pair data;
  int end = 0;
  int k = fscanf(f, "{\"script\":\"%64[0-9a-f]\",\"original\":\"%64[0-9a-f]\",\"loader\":\"%64[0-9a-f]\","
    "\"abba_us\":[%llu,%llu,%llu,%llu],\"abba_kib\":[%llu,%llu,%llu,%llu],\"verdict\":\"pass\"}%n",
    script, a, b, &data.time[0], &data.time[1], &data.time[2], &data.time[3],
    &data.rss[0], &data.rss[1], &data.rss[2], &data.rss[3], &end);
  require(k == 11 && end > 0 && getc(f) == '\n' && getc(f) == EOF, path);
  close_file(f);
  require(strlen(a) == 64 && !strcmp(script, run.input) && !strcmp(a,b), "input or trace mismatch");
  if (!*run.trace) strcpy(run.trace, a);
  require(!strcmp(run.trace, a) && (!strcmp(run.expected, "live") || !strcmp(run.expected, a)),
          "results differ across rounds, instrumentation or archive");
  for (unsigned i = 0; i < 4; i++)
    require(data.time[i] && data.time[i] < BOUND && data.rss[i] && data.rss[i] < BOUND, "invalid ABBA observation");
  return data;
}
static void event(FILE *f, int s, const char *what) {
  char key[32], value[32];
  number enabled, active;
  require(fscanf(f, "%31s %31s", key, value) == 2 && !strcmp(what,key), what);
  if (!strcmp(value, "unavailable")) {
    int err;
    require(fscanf(f, "%d", &err) == 1 && err > 0, "missing perf status");
    printf(",\"%s\":null,\"%s_errno\":%d", key, key, err);
    return;
  }
  require(fscanf(f, "%llu %llu", &enabled, &active) == 2 && active && enabled >= active, "invalid perf coverage");
  number raw = parse(value);
  printf(",\"%s\":%llu,\"%s_running\":%.6f", key, raw, key, (double)active/(double)enabled);
  if (enabled == active) measure(s,key,raw);
}
static void process(unsigned r, int i, int s) {
  char path[80], mode[16];
  snprintf(path, sizeof path, "%u-on/data/%s/vm", r, slot[i]);
  FILE *f = open_file(path, "r");
  number duration, period, gc, pause, start, end;
  require(fscanf(f, "mode %15s wall_ns %llu interval_ns %llu", mode,&duration,&period) == 3 &&
      !strcmp(run.mode,mode) && duration > 0 && period == (run.lab ? 5000000 : 25000000), path);
  printf(",\"vm_ns\":%llu", duration);
  event(f,s,"instructions");
  event(f,s,"cache_misses");
  require(fscanf(f, " gc %llu %llu threads %llu %llu", &gc,&pause,&start,&end) == 4 && pause <= duration, path);
  measure(s,"gc_ns",pause);
  printf(",\"gc_count\":%llu,\"gc_ns\":%llu,\"started\":%llu,\"ended\":%llu",gc,pause,start,end);
  if (run.lab) {
    number n, wait, objects, bytes;
    char kind[16];
    require(fscanf(f, " contended %llu %llu alloc %15s %llu %llu", &n,&wait,kind,&objects,&bytes) == 5 &&
            !strcmp(kind,run.server ? "vm_only" : "sampled"), path);
    measure(s,"contention_ns",wait);
    printf(",\"contention_count\":%llu,\"contention_ns\":%llu,\"allocation_mode\":\"%s\","
        "\"observed_objects\":%llu,\"observed_bytes\":%llu",n,wait,kind,objects,bytes);
  }
  number rounds, runnable, peak, blocked, lost, failed;
  require(fscanf(f, " samples %llu %llu %llu %llu %llu %llu", &rounds,&runnable,&peak,&blocked,&lost,&failed)==6 &&
          rounds && runnable && peak && lost < runnable && !failed, "missing or failed samples");
  printf(",\"samples\":%llu,\"runnable\":%llu,\"peak_threads\":%llu,\"blocked\":%llu,\"lost\":%llu,\"hot\":[",
         rounds,runnable,peak,blocked,lost);
  char label[16], method[384];
  number count, seen = 0;
  unsigned rank = 0;
  for (;;) {
    require(fscanf(f, "%15s", label) == 1, "truncated sample table");
    if (!strcmp(label,"end")) break;
    require(!strcmp(label,"method") && fscanf(f,"%llu %383s", &count,method) == 2 &&
        count && count <= runnable-seen, "bad method count");
    seen += count;
    if (++rank > 12) continue;
    /* Modified UTF-8 from a JVM is not necessarily valid JSON text. Keep raw names in vm. */
    for (char *p=method; *p; ++p)
      if ((unsigned char)*p >= 127 || *p < 32 || *p == '"' || *p == '\\') *p = '?';
    printf("%s{\"method\":\"%s\",\"samples\":%llu,\"estimated_thread_ms\":%.3f}",
           rank==1 ? "" : ",", method,count,(double)count*(double)duration/(double)rounds/1e6);
  }
  require(seen==runnable-lost && getc(f)=='\n' && getc(f)==EOF, "incomplete sample table");
  close_file(f);
  putchar(']');
}
static void phases(unsigned r, int i, int s) {
  char path[80], line[160], tag[16], duration[32], bytes[32], tail;
  snprintf(path,sizeof path,"%u-on/data/%s/spans",r,slot[i]);
  FILE *f = open_file(path,"r");
  phase p[3] = {{.ns=run.times[0]}, {.ns=run.times[1]}, {.ns=run.times[2]}};
  unsigned total = 0;
  for (;;) {
    require(fgets(line,sizeof line,f)!=NULL && strchr(line,'\n')!=NULL, "truncated spans");
    int n = sscanf(line,"%15s %31s %31s %c",tag,duration,bytes,&tail);
    if (n==2 && !strcmp(tag,"end")) {
      require(parse(duration)==total && getc(f)==EOF, "invalid span footer");
      break;
    }
    require(n==3 && total++ < MAX, path);
    int k = !strcmp(tag,"tick") ? 0 : !strcmp(tag,"chunk") ? 1 : !strcmp(tag,"frame") ? 2 : -1;
    require(k>=0 && (k==0 || k==(run.server ? 1 : 2)), "unknown span");
    phase *a = p+k;
    number x = parse(duration);
    require(x && a->sum <= BOUND-x, "invalid elapsed time");
    if (k==0) {
      envelope *w = &run.ticks[s][a->n];
      if (!w->low || w->low>x) w->low=x;
      if (w->high<x) w->high=x;
    }
    a->ns[a->n++] = x;
    a->sum += x;
    if (!strcmp(bytes,"-1")) a->unknown=1;
    else {
      number b = parse(bytes);
      require(a->bytes<=BOUND-b, "allocation overflow");
      a->bytes += b;
    }
  }
  close_file(f);
  require(p[0].n==run.ticks_expected && (run.server || p[2].n==p[0].n), "missing tick or frame");
  if (r==1 && i==0) run.chunk_count = p[1].n;
  require(p[1].n==run.chunk_count, "changed chunk count");
  for (int k=0;k<3;++k) {
    phase *a=p+k;
    if (!a->n) continue;
    qsort(a->ns,a->n,sizeof(number),compare);
    const char *label=phase_name[k];
    printf(",\"%s\":{\"count\":%u,\"sum_ns\":%llu",label,a->n,a->sum);
    unsigned q[]={50,95,99,100};
    for (unsigned v=0;v<4;++v) {
      number value=a->ns[(a->n*q[v]+99)/100-1];
      snprintf(tag,sizeof tag,"%s_p%u",label,q[v]);
      measure(s,tag,value);
      printf(",\"p%u_ns\":%llu",q[v],value);
    }
    if (a->unknown) printf(",\"allocated_bytes\":null}");
    else {
      snprintf(tag,sizeof tag,"%s_bytes",label);
      measure(s,tag,a->bytes);
      printf(",\"allocated_bytes\":%llu}",a->bytes);
    }
  }
}
static number median(number *a, unsigned n) {
  qsort(a,n,sizeof *a,compare);
  return (a[n/2]+a[n/2-1])/2;
}
static unsigned script(unsigned limit) {
  FILE *f=open_file("input.script","r");
  char *line=NULL;
  size_t cap=0;
  unsigned ticks=0;
  while (getline(&line,&cap,f)>=0) {
    unsigned t;
    if (sscanf(line," ticks %u",&t)==1) {
      require(!ticks && t && t<=MAX, "invalid tick count");
      ticks=t;
      if (limit) printf("ticks %u\n",limit);
    } else if (limit && !(sscanf(line," @ %u",&t)==1 && t>limit)) fputs(line,stdout);
  }
  free(line);
  close_file(f);
  require(ticks && limit<=ticks,"invalid prefix");
  return ticks;
}
int main(int argc, char **argv) {
  require(argc==2, "expected the script digest or a prefix length");
  if (strlen(argv[1])!=64) {
    number tick=parse(argv[1]);
    require(tick && tick<=MAX,"invalid prefix");
    script((unsigned)tick);
    return fflush(stdout) || ferror(stdout) ? 2 : 0;
  }
  strcpy(run.input,argv[1]);
  FILE *config = open_file("experiment","r");
  char domain[16], name[96];
  unsigned rounds;
  require(fscanf(config,"%15s %95[a-z0-9-] %15s %u",domain,name,run.mode,&rounds)==4 &&
      rounds && rounds <= ROUND_LIMIT, "invalid experiment");
  close_file(config);
  run.lab = !strcmp(run.mode,"lab");
  run.server = !strcmp(domain,"server");
  require((run.server || !strcmp(domain,"client")) && (run.lab || !strcmp(run.mode,"observe")), "experiment mode");
  FILE *expected=open_file("expected","r");
  require(fscanf(expected,"%64s",run.expected)==1, "no expected answer");
  close_file(expected);
  if (run.lab) run.ticks_expected=script(0);
  run.values=open_file("values.tsv","wx");
  printf("{\"domain\":\"%s\",\"case\":\"%s\",\"mode\":\"%s\",\"runs\":[\n",domain,name,run.mode);
  for (unsigned r=1;r<=rounds;r++) {
    pair clean=agreement(r,"off"), active=agreement(r,"on");
    for (int i=0;i<4;i++) {
      int s = i==1 || i==2;
      unsigned at=2*(r-1)+(unsigned)(i>1);
      run.off[s][at]=clean.time[i];
      run.on[s][at]=active.time[i];
      printf("%s{\"round\":%u,\"side\":\"%s\",\"slot\":\"%s\",\"clean_us\":%llu,\"profiled_us\":%llu,\"rss_kib\":%llu",
             r==1 && i==0 ? "" : ",\n",r,side[s],slot[i],clean.time[i],active.time[i],clean.rss[i]);
      measure(s,"wall_us",clean.time[i]);
      measure(s,"rss_kib",clean.rss[i]);
      process(r,i,s);
      if (run.lab) phases(r,i,s);
      printf("}");
    }
  }
  close_file(run.values);
  printf("],\"script\":\"%s\",\"trace\":\"%s\",\"overhead\":{",run.input,run.trace);
  for (int s=0;s<2;s++) {
    number a=median(run.off[s],2*rounds), b=median(run.on[s],2*rounds);
    printf("%s\"%s\":{\"clean_us\":%llu,\"profiled_us\":%llu,\"delta_pct\":%.3f}",
      s ? "," : "",side[s],a,b,100.0*((double)b/(double)a-1));
  }
  puts("}}");
  FILE *ticks=open_file("ticks.tsv","wx");
  for (unsigned i=0;i<run.ticks_expected;i++)
    fprintf(ticks,"%u\t%llu\t%llu\t%llu\t%llu\n",i+1,run.ticks[0][i].low,run.ticks[0][i].high,run.ticks[1][i].low,run.ticks[1][i].high);
  close_file(ticks);
  require(!fflush(stdout) && !ferror(stdout), "lost report");
}
