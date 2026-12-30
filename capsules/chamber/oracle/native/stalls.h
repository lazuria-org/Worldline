/* The fixed b1.7.3 desktop trip advances one tick every six frames.
 * Capture the original prefix for a rerun. Time is an observation, not a trace key. */
static J stall_trace(J rows, int limit) {
  need(limit > 0, "choose a positive frame limit in ms");
  J events = A();
  I worst = 0;
  int frame = 0, slow = -1;
  bool complete = false, trip = false;
  EACH(row, rows) {
    T line = text(row);
    if (prefix(line, "STREAM_FRAME ")) {
      J fields = words(line);
      need(!trip && frame < 360 && len(fields) == 7 && integer(strAt(fields, 1)) == frame,
           "missing or out-of-order frame");
      I utc = integer(strAt(fields, 2)), ns = 0, largest = -1;
      T phases[] = {"movement", "submit", "wait"};
      int phase = 0;
      J costs = D();
      for (int j = 0; j < 3; j++) {
        I elapsed = integer(strAt(fields, 3+j));
        need(elapsed >= 0 && elapsed <= LLONG_MAX-ns, "invalid phase duration");
        ns += elapsed;
        set(costs, phases[j], N(elapsed));
        if (elapsed > largest) {
          largest = elapsed;
          phase = j;
        }
      }
      I bytes = integer(strAt(fields, 6));
      need(utc > 0 && ns > 0 && bytes >= 0, "invalid frame counters");
      if (ns > worst) {
        worst = ns;
        slow = frame;
      }
      if (ns >= (I)limit * 1000000)
        add(events, O("frame", N(frame), "tick", N(frame/6), "ticks_here", B(frame%6==0),
                      "phase", S_(phases[phase]), "utc_ms", N(utc), "ns", N(ns),
                      "costs_ns", costs, "bytes", N(bytes), "replay_through", N(frame+1)));
      frame++;
    } else if (prefix(line, "STREAM_TRIP ")) {
      J fields = words(line);
      need(!trip && frame == 360 && len(fields)==7 && eq(strAt(fields,1),"frames=360") &&
           eq(strAt(fields,2),"ticks=60") && eq(strAt(fields,6),fmt("max=%lld",worst)),
           "trip totals do not match frames");
      trip = true;
    } else if (prefix(line, "LIVESCENE passed")) {
      need(trip && !complete && eq(join(words(line)," "),"LIVESCENE passed"), "invalid completion");
      complete = true;
    }
  }
  need(complete, "missing complete desktop trip");
  return O("events", events, "worst_frame", N(slow), "worst_ns", N(worst));
}

static J stall_log(T file, int limit) {
  T input = readfile(file);
  J run = stall_trace(split(input,"\n"),limit);
  set(run,"trace_sha256",S_(hash(input)));
  return run;
}

static J stalls(void) {
  int limit=count("limit-ms",50);
  J first=stall_log(strAt(args,0),limit);
  J report=O("route", S_("b173-travel-128"), "limit_ms", N(limit), "capture", first);
  if (flag("repeat")) {
    J second=stall_log(opt("repeat",""),limit);
    need(!same(field(first,"trace_sha256"),field(second,"trace_sha256")), "reused trace");
    J hits=A();
    EACH(a,field(first,"events")) EACH(b,field(second,"events"))
      if (num(a,"frame")==num(b,"frame") && eq(s(a,"phase"),s(b,"phase")))
        add(hits,O("frame",field(a,"frame"),"phase",field(a,"phase")));
    set(report,"repeat",second);
    set(report,"recurring",hits);
  }
  return report;
}
