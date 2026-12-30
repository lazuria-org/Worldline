/* A pair is comparable only after both arms finish every trip over the same new chunks.
 * Recompute tick costs from samples. Host time includes pacing and is reported separately. */
enum { TRAVEL_TICKS = 320 };

static int trip_order(const void *left, const void *right) {
  I a = *(const I *)left, b = *(const I *)right;
  return (a > b) - (a < b);
}

static I trip_value(J fields, int index, T key) {
  T token = strAt(fields, index);
  need(prefix(token, key), "wrong travel counter");
  return integer(token + strlen(key));
}

static J trip_summary(I *costs, int count_) {
  need(count_ > 0, "missing tick sample");
  qsort(costs, count_, sizeof *costs, trip_order);
  int over = 0;
  I sum = 0;
  for (int i = 0; i < count_; i++) {
    need(costs[i] > 0 && costs[i] <= LLONG_MAX - sum, "invalid tick duration");
    sum += costs[i];
    if (costs[i] >= 50000000) over++;
  }
  return O("ticks", N(count_), "busy_ns", N(sum), "median_ns", N(costs[(count_ - 1) / 2]),
           "p95_ns", N(costs[(95 * count_ - 1) / 100]), "p99_ns", N(costs[(99 * count_ - 1) / 100]),
           "maximum_ns", N(costs[count_ - 1]), "at_least_50ms", N(over));
}

typedef struct {
  I worst, peak_gc, total_gc, peak_heap, tick_cpu;
  int count, gc_windows;
  J slowest, largest_gc;
} TripMeter;

static void trip_sample(TripMeter *meter, T line, I duration) {
  J fields = words(line);
  int tick = meter->count;
  need(len(fields) == 6 && integer(strAt(fields, 1)) == tick, "missing or unordered travel diagnostics");
  I gc = integer(strAt(fields, 2)), cpu = integer(strAt(fields, 3)), heap = integer(strAt(fields, 4));
  I utc = integer(strAt(fields, 5));
  need(gc >= 0 && gc <= 900000 && cpu >= 0 && cpu <= 900000000000LL &&
       heap > 0 && heap <= ((I)6 << 30) && utc > 0, "invalid GC, CPU or heap measurement");
  meter->count++;
  meter->total_gc += gc;
  meter->tick_cpu += cpu;
  if (heap > meter->peak_heap) meter->peak_heap = heap;
  if (gc) meter->gc_windows++;
  if (duration > meter->worst || gc > meter->peak_gc) {
    J row = O("tick", N(tick), "tick_ns", N(duration), "window_gc_ms", N(gc),
            "thread_cpu_ns", N(cpu), "end_utc_ms", N(utc));
    if (duration > meter->worst) {
      meter->worst = duration;
      meter->slowest = row;
    }
    if (gc > meter->peak_gc) {
      meter->peak_gc = gc;
      meter->largest_gc = row;
    }
  }
}

static J trip_meter(TripMeter meter, T collector, I wall) {
  need(meter.count == TRAVEL_TICKS && meter.slowest && meter.total_gc <= wall / 1000000 + 1000,
       "incomplete or inconsistent travel diagnostics");
  return O("collector", S_(collector), "peak_heap_bytes", N(meter.peak_heap),
           "thread_cpu_ns", N(meter.tick_cpu), "intervals_with_gc", N(meter.gc_windows),
           "total_window_gc_ms", N(meter.total_gc), "worst_tick", meter.slowest,
           "largest_gc_window", meter.largest_gc ? meter.largest_gc : json_null());
}

static J trip_trace(T log, bool candidate, int players, int seed, J chunks, int lanes, T collector) {
  TripMeter meter = {0};
  bool observed = false;
  I costs[TRAVEL_TICKS], generation[TRAVEL_TICKS], elapsed = 0, hits = 0;
  int guests = 0, ticks = 0, loaded = 0, busy = 0;
  int expected = lanes * 13 * (TRAVEL_TICKS / 16);
  bool ready_ = false, route = false, saved = false;
  J all = NULL, packets = A(), seen = D();
  need(strstr(log, "Starting Minecraft server on 127.0.0.1:29821") && strstr(log, "EXPEDITION meter pk\n") && !strstr(log, "aborting lighting") &&
           !strstr(log, "[SEVERE]") && !strstr(log, "AssertionError") && !strstr(log, "Exception in thread"),
       "missing terrain observer or incomplete simulation");
  need((strstr(log, "BORON_READY classic server stock\n") != NULL) == candidate &&
           (strstr(log, "BORON_FORECAST pk calls=3\n") != NULL) == candidate &&
           (strstr(log, "EXPEDITION meter dev/boron/Forecast$Job\n") != NULL) == candidate,
       "wrong dedicated server witnesses");
  char *cursor = fmt("%s", log), *line;
  while ((line = strsep(&cursor, "\n"))) {
    if (prefix(line, "OBSERVE ")) {
      need(collector && !observed && !ready_ &&
           eq(line, fmt("OBSERVE lanes=%d gc=%s processors=6", lanes, collector)), "wrong collector or terrain lanes");
      observed = true;
    } else if (prefix(line, "EXPEDITION ready ")) {
      need(!collector || observed, "missing travel configuration");
      need(!ready_ && eq(line, fmt("EXPEDITION ready %d %d seed=%d", players, TRAVEL_TICKS, seed)),
           "unexpected travel setup");
      ready_ = true;
    } else if (prefix(line, "GUEST ")) {
      J fields = words(line);
      T id = fmt("Scout%d", guests);
      need(ready_ && !ticks && guests < players && len(fields) == 4 && eq(strAt(fields, 1), id) &&
               strstr(log, fmt(" %s [/127.0.0.1:", id)) && trip_value(fields, 3, "corrections=") == 0,
           "missing traveller, correction or missing login");
      I received = trip_value(fields, 2, "packets=");
      need(received > 0, "no chunk packets received");
      add(packets, N(received));
      guests++;
    } else if (prefix(line, "STEP ")) {
      J fields = words(line);
      need(guests == players && ticks < TRAVEL_TICKS && len(fields) == 4 && integer(strAt(fields, 1)) == ticks,
           "missing or unordered tick");
      I duration = integer(strAt(fields, 2)), generated = integer(strAt(fields, 3));
      need(generated >= 0 && generated <= expected - loaded, "wrong generation count");
      loaded += (int)generated;
      costs[ticks++] = duration;
      if (generated) generation[busy++] = duration;
    } else if (prefix(line, "SAMPLE ")) {
      need(observed && ticks == TRAVEL_TICKS && meter.count < ticks && !len(chunks) && !route,
           "unexpected travel diagnostics");
      trip_sample(&meter, line, costs[meter.count]);
    } else if (prefix(line, "CHUNK ")) {
      T key = line + 6;
      need(ticks == TRAVEL_TICKS && !route && len(chunks) < expected && *key && strlen(key) <= 16 &&
               strspn(key, "0123456789abcdef") == strlen(key), "bad chunk witness");
      need(!get(seen, key), "duplicate chunk");
      set(seen, key, B(true));
      add(chunks, S_(key));
    } else if (prefix(line, "ROUTE ")) {
      need(!route && loaded == expected && len(chunks) == expected &&
               eq(line, fmt("ROUTE %d %d %d", players, TRAVEL_TICKS, expected)), "incomplete travel");
      route = true;
    } else if (prefix(line, "TIME ")) {
      J fields = words(line);
      need(route && !all && len(fields) == 8, "missing route or repeated timing");
      all = trip_summary(costs, ticks);
      elapsed = trip_value(fields, 1, "elapsed=");
      hits = trip_value(fields, 7, "hits=");
      need(elapsed >= num(all, "busy_ns") && elapsed <= 900000000000LL &&
               trip_value(fields, 2, "p50=") == num(all, "median_ns") &&
               trip_value(fields, 3, "p95=") == num(all, "p95_ns") &&
               trip_value(fields, 4, "p99=") == num(all, "p99_ns") &&
               trip_value(fields, 5, "max=") == num(all, "maximum_ns") &&
               trip_value(fields, 6, "over=") == num(all, "at_least_50ms"), "inconsistent tick statistics");
      need(candidate ? (hits > 0 && hits <= 3 * loaded) : hits == 0, "unexpected forecast usage");
    } else if (eq(line, "EXPEDITION saved")) {
      need(all && !saved, "missing measurement before shutdown");
      saved = true;
    }
  }
  need(saved, "no saved server");
  J arm = O("ticks", all, "ticks_with_generation", trip_summary(generation, busy), "elapsed_ns", N(elapsed),
           "tps_milli", N(1000000000000LL * ticks / elapsed), "new_chunks", N(loaded), "sample_hits", N(hits),
           "chunk_packets", packets, "log_sha256", S_(hash(log)));
  if (collector) set(arm, "diagnostics", trip_meter(meter, collector, elapsed));
  return arm;
}

static void travel_pair(T dir, J pairs, int players, int seed, T suffix, int lanes, T collector) {
  J control = A(), candidate = A();
  T a = readfile(path(dir, fmt("control-%d-%d%s.log", players, seed, suffix)));
  T b = readfile(path(dir, fmt("candidate-%d-%d%s.log", players, seed, suffix)));
  J before = trip_trace(a, false, players, seed, control, lanes, collector);
  J after = trip_trace(b, true, players, seed, candidate, lanes, collector);
  need(json_equal(control, candidate), "different new chunk positions");
  J pair = O("players", N(players), "seed", N(seed), "control", before, "candidate", after);
  if (collector) set(pair, "terrain_lanes", N(lanes));
  add(pairs, pair);
}

static J expedition(void) {
  T dir = strAt(args, 0);
  T inputs = readfile(path(dir, "inputs.sha256"));
  need(strlen(inputs) > 66 && hexadecimal(slice(inputs, 64)) && prefix(inputs + 64, "  ") &&
           strstr(inputs, "/boron-classic.jar\n") && strstr(inputs, "/meter.jar\n") &&
           strstr(inputs, "\n033a127e4a25a60b038f15369c89305a3d53752242a1cff11ae964954e79ba4d  "),
       "missing travel inputs");
  T profile = NULL;
  char *cursor = fmt("%s", inputs), *entry;
  while ((entry = strsep(&cursor, "\n"))) {
    T name = strrchr(entry, '/');
    if (!name || !prefix(name, "/profile-")) continue;
    T tag = name + strlen("/profile-");
    need(!profile && (eq(tag, "8") || eq(tag, "50") || eq(tag, "standard") || eq(tag, "gc")),
         "unknown or ambiguous travel profile");
    need(prefix(entry, fmt("%s  ", hash(fmt("%s\n", tag)))), "wrong travel profile digest");
    profile = tag;
  }
  J pairs = A();
  if (profile && eq(profile, "gc")) {
    J old = A(), newer = A();
    J serial = trip_trace(readfile(path(dir, "candidate-4--173-serial.log")), true, 4, -173, old, 4, "Copy");
    J g1 = trip_trace(readfile(path(dir, "candidate-4--173-g1.log")), true, 4, -173, newer, 4, "G1 Young Generation");
    need(json_equal(old, newer), "collector runs saw different new chunks");
    add(pairs, O("players", N(4), "seed", N(-173), "serial", serial, "g1", g1));
  } else if (profile && eq(profile, "50")) {
    travel_pair(dir, pairs, 50, 173, "-shared", 1, "G1 Young Generation");
    travel_pair(dir, pairs, 50, 173, "-spread", 50, "G1 Young Generation");
  } else {
    for (int seed = 173; seed >= -173; seed -= 346) {
      if (profile && eq(profile, "8")) {
        travel_pair(dir, pairs, 8, seed, "", 8, "G1 Young Generation");
      } else {
        for (int n = 2; n <= 4; n += 2) travel_pair(dir, pairs, n, seed, "", n, profile ? "Copy" : NULL);
      }
    }
  }
  J report = O("scope", S_("local dedicated server, scripted travel, 320 blocks per guest"),
           "candidate_sha256", S_(slice(inputs, 64)), "inputs", S_(hash(inputs)),
           "pairs", pairs, "comparable", B(true));
  if (profile) set(report, "profile", S_(profile));
  return report;
}
