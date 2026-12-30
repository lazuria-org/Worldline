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

/* A private StationAPI lap has its own schema. Counters may overlap.
 * Report a dominant interval only if it accounts for over half the frame. */
static J station_lap(J rows, int limit) {
  need(limit > 0, "choose a positive frame limit in ms");
  if (len(rows)==962 && eq(strAt(rows,961),"")) json_array_remove(rows,961);
  need(len(rows)==961 && eq(join(words(strAt(rows,0))," "),
       "frame_ns callback_ns update_ns allocated allocated_frame gc_ms gc_count heap utc frame simulation_ns chunks"),
       "expected one complete 960-frame scene");
  J events=A();
  I worst=0, slow=-1;
  for (int frame=0;frame<960;frame++) {
    J row=words(strAt(rows,frame+1));
    need(len(row)==12, "incomplete scene row");
    I v[12];
    for (int j=0;j<12;j++) {
      v[j]=integer(strAt(row,j));
      need(v[j]>=0, "negative scene counter");
    }
    I ns=v[0];
    need(v[9]==frame && v[8]>0 && ns>0 && v[1]<=ns && v[2]<=ns && v[10]<=ns,
         "invalid scene frame or duration");
    if (ns>worst) { worst=ns; slow=frame; }
    if (ns<(I)limit*1000000) continue;
    int dominant=(v[1]>ns/2)+(v[2]>ns/2)+(v[10]>ns/2);
    T phase=dominant!=1 ? "unattributed" : v[10]>ns/2 ? "simulation" :
            v[2]>ns/2 ? "update" : "callback";
    add(events,O("frame",N(frame),"phase",S_(phase),"ns",N(ns),"utc_ms",N(v[8]),
                 "costs_ns",O("callback",N(v[1]),"update",N(v[2]),"simulation",N(v[10])),
                 "allocated_frame",N(v[4]),"gc_ms",N(v[5]),"gc_count",N(v[6]),"chunks",N(v[11]),
                 "replay_through",N(frame+1)));
  }
  return O("events",events,"worst_frame",N(slow),"worst_ns",N(worst));
}

static J stall_log(T file, int limit, T *route) {
  T input = readfile(file);
  bool scene=prefix(input,"frame_ns\t");
  *route=scene ? "stationapi-lap-960" : "b173-travel-128";
  J rows=split(input,"\n");
  J run=scene ? station_lap(rows,limit) : stall_trace(rows,limit);
  set(run,"trace_sha256",S_(hash(input)));
  return run;
}

static J stalls(void) {
  int limit=count("limit-ms",50);
  T route;
  J first=stall_log(strAt(args,0),limit,&route);
  J report=O("route", S_(route), "limit_ms", N(limit), "capture", first);
  if (flag("repeat")) {
    T other;
    J second=stall_log(opt("repeat",""),limit,&other);
    need(eq(route,other), "different route formats");
    need(!same(field(first,"trace_sha256"),field(second,"trace_sha256")), "reused trace");
    J hits=A();
    EACH(a,field(first,"events")) EACH(b,field(second,"events"))
      if (num(a,"frame")==num(b,"frame") && !eq(s(a,"phase"),"unattributed") && eq(s(a,"phase"),s(b,"phase")))
        add(hits,O("frame",field(a,"frame"),"phase",field(a,"phase")));
    set(report,"repeat",second);
    set(report,"recurring",hits);
  }
  return report;
}
