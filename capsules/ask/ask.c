#define _GNU_SOURCE
#include "../file/capsule.h"
#include "../sealed/capsule.h"
#include "../sha256/capsule.h"
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

enum { TRIES = 2 }; /* a process can be killed for reasons that are not its own */
typedef struct { pid_t pid; int said, log; } game; /* what it says goes to memory, never to the disk */
typedef struct { const char *situation, *why; sha256_hex hash; game in; int tries; } job;
typedef struct { const char *original, *kept; str who; arena memory; } desk;

static game start(const char *original, const char *situation) {
  game g = {0, memfd_create("said", MFD_CLOEXEC), memfd_create("log", MFD_CLOEXEC)};
  if ((g.pid = fork()) < 0) die("cannot start a process");
  if (g.pid) return g;
  prctl(PR_SET_PDEATHSIG, SIGTERM); /* nobody would read its answer */
  dup2(g.said, 1), dup2(g.log, 2);
  const int priority = nice(10);
  (void)priority; /* A scheduling preference cannot invalidate a complete game answer. */
  execl(original, original, situation, (char *)NULL);
  dprintf(2, "cannot run %s\n", original);
  _exit(127);
}

static file read_back(int fd) {
  char path[64];
  snprintf(path, sizeof path, "/proc/self/fd/%d", fd);
  const file f = file_map(path);
  close(fd);
  return f;
}

static str last_line(str s) {
  while (s.n && s.p[s.n - 1] == '\n') s.n--;
  const char *cut = memrchr(s.p, '\n', s.n);
  return cut ? (str){cut + 1, s.n - (size_t)(cut + 1 - s.p)} : s;
}

static const char *place_of(desk *d, str situation) {
  const sha256_hex key = sha256(arena_str(&d->memory, "%s\n%.*s", sha256(situation).hex, STR_ARG(d->who)));
  return arena_str(&d->memory, "%s/%s", d->kept, key.hex).p;
}

static bool known(desk *d, job *j) {
  const file asked = file_map(j->situation);
  if (!asked.ok) die("cannot read %s", j->situation);
  const file f = file_map(place_of(d, asked.text));
  snprintf(j->hash.hex, sizeof j->hash.hex, "%s", f.text.p); /* after a power cut a file can be there and be empty */
  file_unmap(f), file_unmap(asked);
  return *j->hash.hex;
}

static void keep(desk *d, job *j, str situation) {
  const char *place = place_of(d, situation), *part = arena_str(&d->memory, "%s.part", place).p;
  FILE *f = fopen(part, "w");
  if (!f || fprintf(f, "%s\n%.*s\n", j->hash.hex, STR_ARG(d->who)) < 0 || fclose(f) || rename(part, place)) die("cannot write to %s", d->kept);
}

static void hear(desk *d, job *j, int status) {
  const file said = read_back(j->in.said), log = read_back(j->in.log), asked = file_map(j->situation);
  const sha256_hex hash = sha256(said.text);
  if (status) j->why = arena_str(&d->memory, "the original stopped: %.*s", STR_ARG(last_line(log.text))).p;
  else if (sealed(asked.text, S(hash.hex), said.text, &j->why) == SEAL_MATCHES) j->hash = hash, keep(d, j, asked.text);
  j->in.pid = 0;
  file_unmap(said), file_unmap(log), file_unmap(asked);
}

static str who_is(const char *original) {
  const game g = start(original, NULL);
  int status;
  waitpid(g.pid, &status, 0);
  const file said = read_back(g.said), log = read_back(g.log);
  const str who = last_line(said.text);
  if (status || !who.n) die("the original does not say who it is: %.*s", STR_ARG(last_line(log.text)));
  return who;
}

int main(int argc, char **argv) {
  if (argc < 4) die("usage: ask ORIGINAL KEPT SITUATION...");
  cpu_set_t mine;
  sched_getaffinity(0, sizeof mine, &mine);
  const int count = argc - 3, room = CPU_COUNT(&mine);
  if (flock(open(argv[2], O_RDONLY | O_DIRECTORY | O_CLOEXEC), LOCK_EX | LOCK_NB)) die("%s is not a folder, or another ask is using it", argv[2]);
  desk d = {argv[1], argv[2], who_is(argv[1]), arena_new((size_t)1 << 36)};
  job *jobs = arena_take(&d.memory, (size_t)count * sizeof *jobs);
  for (int i = 0; i < count; i++) jobs[i] = (job){.situation = argv[3 + i]};
  int asked = 0, missing = 0;
  for (int next = 0, busy = 0; next < count || busy;) {
    if (next < count && busy < room) {
      job *j = &jobs[next++];
      if (!known(&d, j)) j->in = start(d.original, j->situation), j->tries = 1, busy++, asked++;
      continue;
    }
    int status;
    const pid_t gone = wait(&status);
    job *j = jobs;
    while (j->in.pid != gone) j++;
    hear(&d, j, status);
    if (!*j->hash.hex && j->tries++ < TRIES) j->in = start(d.original, j->situation); else busy--;
  }
  for (int i = 0; i < count; i++) {
    const bool has = *jobs[i].hash.hex;
    printf("%s %s %s\n", has ? "+" : "?", has ? jobs[i].hash.hex : jobs[i].situation, has ? jobs[i].situation : jobs[i].why);
    missing += !has;
  }
  printf("%d of %d situations have an answer, %d asked now, by %.*s\n", count - missing, count, asked, STR_ARG(d.who));
  return fflush(stdout) ? 2 : missing ? 4 : 0;
}
