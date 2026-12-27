// Bounded, replayable comparisons for external Playtest drivers.
// A fresh process owns each arm. An incomplete or unstable run has no verdict.
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

enum { cohorts = 128, samples = 101, rounds = 3, total = 2 * rounds * samples };

static FILE *launch(const char *driver, const char *mode, const char *seed, pid_t *child) {
  int fds[2];
  if (pipe(fds) != 0)
    return NULL;
  *child = fork();
  if (*child == 0) {
    close(fds[0]);
    if (dup2(fds[1], STDOUT_FILENO) < 0)
      _exit(2);
    close(fds[1]);
    execl(driver, driver, mode, seed, (char *)NULL);
    _exit(2);
  }
  close(fds[1]);
  if (*child == -1) {
    close(fds[0]);
    return NULL;
  }
  FILE *stream = fdopen(fds[0], "r");
  if (!stream) {
    close(fds[0]);
    waitpid(*child, NULL, 0);
  }
  return stream;
}

static int finished(FILE *stream, pid_t child) {
  int end = fgetc(stream) == EOF && !ferror(stream);
  int status;
  pid_t pid;
  fclose(stream);
  do {
    pid = waitpid(child, &status, 0);
  } while (pid < 0 && errno == EINTR);
  return end && pid == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

// Numeric tokens only. Avoid scanf overflow and reject partial lines and binary output.
static int row(FILE *in, uint64_t *fields, int count) {
  for (int i = 0; i < count; i++) {
    uint64_t x = 0;
    int c = fgetc(in);
    if (c < '0' || c > '9')
      return 0;
    for (int n = 0; c >= '0' && c <= '9'; n++, c = fgetc(in)) {
      unsigned digit = (unsigned)(c - '0');
      if (n == 20 || x > (UINT64_MAX - digit) / 10)
        return 0;
      x = x * 10 + digit;
    }
    if (c != (i + 1 == count ? '\n' : '\t'))
      return 0;
    fields[i] = x;
  }
  return 1;
}

static int chamber(const char *driver, const char *seed) {
  uint64_t trace[cohorts][4] = {{0}};
  for (int repeat = 0; repeat < 2; repeat++) {
    pid_t child;
    FILE *in = launch(driver, "chamber", seed, &child);
    if (!in)
      return 2;
    int ok = 1;
    for (int i = 0; i < cohorts; i++) {
      uint64_t current[4];
      if (!row(in, current, 4) || current[0] != (uint64_t)i ||
          (repeat && memcmp(trace[i], current, sizeof current))) {
        ok = 0;
        break;
      }
      memcpy(trace[i], current, sizeof current);
    }
    if (!finished(in, child) || !ok)
      return 2;
  }
  int caught = 0, differences = 0;
  for (int i = 0; i < cohorts; i++) {
    uint64_t *p = trace[i];
    printf("%d\t%" PRIu64 "\t%" PRIu64 "\t%" PRIu64 "\n", i, p[1], p[2], p[3]);
    if (p[1] != p[3])
      caught++;
    if (p[1] != p[2]) {
      if (!differences)
        fprintf(stderr, "replay seed=%s cohort=%d\n", seed, i);
      differences++;
    }
  }
  fprintf(stderr, "seed=%s stable=%d differences=%d mutant_detected=%d\n", seed, cohorts, differences,
          caught);
  return differences ? 1 : caught ? 0 : 2;
}

static int order(const void *left, const void *right) {
  uint64_t x = *(const uint64_t *)left, y = *(const uint64_t *)right;
  return (x > y) - (x < y);
}

static int lab(const char *driver, const char *seed) {
  uint64_t times[2][total], answers[samples];
  int used[2] = {0};
  for (int run = 0; run < 4 * rounds; run++) {
    int b = run % 4 == 1 || run % 4 == 2;
    pid_t child;
    FILE *in = launch(driver, b ? "candidate" : "reference", seed, &child);
    if (!in)
      return 2;
    int rc = 0;
    for (int sample = 0; sample < samples; sample++) {
      uint64_t f[3];
      if (!row(in, f, 3) || f[0] != (uint64_t)sample || !f[1]) {
        rc = 2;
        break;
      }
      if (!run)
        answers[sample] = f[2];
      if (answers[sample] != f[2])
        rc = b ? 1 : 2;
      times[b][used[b]++] = f[1];
      printf("%d\t%c\t%d\t%" PRIu64 "\t%" PRIu64 "\n", run, b ? 'B' : 'A', sample, f[1], f[2]);
    }
    if (!finished(in, child))
      return 2;
    if (rc)
      return rc;
  }
  for (int arm = 0; arm < 2; arm++) {
    qsort(times[arm], total, sizeof(uint64_t), order);
    fprintf(stderr, "%c batches=%d median_ns=%" PRIu64 " p99_ns=%" PRIu64 "\n", arm ? 'B' : 'A', total,
            times[arm][(total - 1) / 2], times[arm][(total * 99 - 1) / 100]);
  }
  return 0;
}

int main(int argc, char **argv) {
  if (argc != 4 || !*argv[3] || strlen(argv[3]) > 9 || strspn(argv[3], "0123456789") != strlen(argv[3])) {
    fprintf(stderr, "usage: experiment chamber|lab EXECUTABLE DECIMAL_SEED\n");
    return 2;
  }
  int rc = !strcmp(argv[1], "chamber") ? chamber(argv[2], argv[3])
           : !strcmp(argv[1], "lab")   ? lab(argv[2], argv[3])
                                       : 2;
  if (fflush(stdout) != 0 || ferror(stdout))
    rc = 2;
  if (rc)
    fprintf(stderr, "%s\n", rc == 1 ? "disagreement" : "unresolved");
  return rc;
}
