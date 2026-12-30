/* Rejudge both ends of a real menu transaction. A client-side prediction is
 * never an acknowledgement. The server changes a nearby block after each
 * committed move, which the guest must observe before the next interaction. */
typedef enum { PEER_CHEST, PEER_PIPE, PEER_LOGISTICS } PeerRoute;

static J peer_endpoint(T log, bool host, bool candidate, PeerRoute route, bool aero) {
  bool pipe=route==PEER_PIPE, logistics=route==PEER_LOGISTICS;
  /* Bits from the guest chest to the provider are 0..3. The shared junction
   * at bit 2 branches through bits 4 and 5 to the top of the machine. */
  T routed[] = {"LOGISTICS provider 1 basic 3 request 2",
                "LOGISTICS unavailable 14 rejected",
                "LOGISTICS quiet 40 stock 3 input 0 chest 0 moving 0",
                "LOGISTICS order 15 machine",
                "LOGISTICS delivered path 60 stock 2 input 1 chest 0 moving 0",
                "LOGISTICS order 15 chest",
                "LOGISTICS delivered path 15 stock 1 input 1 chest 1 moving 0"};
  int route_count = (int)(sizeof routed / sizeof routed[0]), seen = 0;
  T expected[2][3]={{"TRANSFER received 1 0 0","TRANSFER confirmed 0 1 0","TRANSFER settled 1 0 0"},
                    {"TRANSFER stocked 1 0 0","TRANSFER taken 0 1 0","TRANSFER returned 1 0 0"}};
  T marker=host ? "PEER fixture " : "PEER opening ";
  T here_=NULL;
  int adapter=0,poses=0,joined=0,logins=0,feeds=0,stopped=0,ledger=0,row=0;
  bool ok=true;
  int machine=0;
  char *cursor=fmt("%s",log),*line;
  while ((line=strsep(&cursor,"\n"))) {
    if (eq(line,"BORON_READY client")) adapter++;
    if (eq(line,"AERO_PACK poses=32 draws=5")) poses++;
    if (eq(line,host ? "PEER joined" : "PEER connected")) joined++;
    if (prefix(line,"[host] BoronTrial [/127.0.0.1:") && strstr(line," logged in with entity id ")) logins++;
    if (prefix(line,marker)) {
      need(!here_ && joined==1,"missing peer or duplicate fixture");
      here_=line+strlen(marker);
      J xyz=words(here_);
      need(len(xyz)==3,"expected the observed chest position");
      for (int i=0;i<3;i++) integer(strAt(xyz,i));
    }
    if (prefix(line,"LOGISTICS ")) {
      need(host && logistics && here_ && !feeds && !row && seen<route_count,"unexpected logistics observation");
      if (!eq(line,routed[seen++])) ok=false;
    }
    if (prefix(line,"FEED ")) {
      T source=logistics ? "FEED logistics 1" : pipe ? "FEED pipe 1" : "FEED chest 1";
      need(!logistics || seen==route_count,"missing logistics route evidence");
      need(host && here_ && !row && eq(line,source),"wrong source");
      feeds++;
    }
    if (prefix(line,"MACHINE ")) {
      need(host && pipe && feeds==1 && row<3 && !stopped,"unexpected machine observation");
      if (eq(line,"MACHINE top 1")) {
        need(!machine && !row,"duplicate or late machine injection");
        machine=1;
      } else {
        need(machine==1,"missing injection or duplicate machine delivery");
        if (!eq(line,"MACHINE input 1 other 0 moving 0")) ok=false;
        machine=2;
      }
    }
    if (prefix(line,"TRANSFER ")) {
      need(here_ && feeds==(int)host && !stopped && row<3,"out of order peer observation");
      if (!eq(line,expected[host][row])) ok=false;
      row++;
    }
    if (prefix(line,"[host] conservation ")) {
      need(row==3 && !stopped,"premature stop");
      if (!prefix(line,"[host] conservation moves=4 violations=0 crafts=0 items=")) ok=false;
      ledger++;
    }
    if (eq(line,"[host] Stopped")) stopped++;
  }
  need(joined==1 && logins==(int)host && row==3 && ledger==(int)host && stopped==(int)host,
       "missing peer, inventory, conservation or shutdown witness");
  need(machine==(host && pipe ? 2 : 0),"missing top-fed machine transfer");
  need(adapter==(int)candidate && poses==(int)aero,"wrong mod witnesses");
  return O("chest",S_(here_),"log_sha256",S_(hash(log)),"matched",B(ok));
}

static J peer_transfer(void) {
  T dir=strAt(args,0);
  T inputs=readfile(path(dir,"inputs.sha256"));
  need(strlen(inputs)>66 && hexadecimal(slice(inputs,64)) && prefix(inputs+64,"  ") &&
       strstr(inputs,"  driver.jar\n") && strstr(inputs,"  pack/mods/peer.jar\n"),
       "missing candidate or private peer driver");
  bool silver=strstr(inputs,"  pack/mods/buildcraft-client-B-transport-3.1.5.zip\n")!=NULL;
  bool logistics=strstr(inputs,"  logistics-v1\n")!=NULL;
  need(!logistics || (silver && strstr(inputs,"  pack/mods/LogisticsPipes-BC3-0.2.5B.zip\n")),
       "missing logistics installation");
  bool aero=strstr(inputs,"  pack/mods/aero-pack-test.jar\n")!=NULL;
  PeerRoute route=logistics ? PEER_LOGISTICS : silver ? PEER_CHEST : PEER_PIPE;
  J arms=D();
  STRS(id,"control","candidate") {
    bool added=eq(id,"candidate");
    J pair_=D();
    STRS(side,"host","guest") {
      T body=readfile(path(dir,fmt("%s-%s.log",id,side)));
      need(strstr(body,silver ? "Starting BuildCraft 3.1.5" : "Mod Loaded: mod_BuildCraftTransport 2.1.1"),
           "wrong pack transport");
      J witness=peer_endpoint(body,eq(side,"host"),added,route,aero);
      if (!truth(field(witness,"matched"))) result=1;
      set(pair_,side,witness);
    }
    need(eq(s(field(pair_,"host"),"chest"),s(field(pair_,"guest"),"chest")),"peers saw different chests");
    set(arms,id,pair_);
  }
  return O("scope",S_(logistics ? "Silver routed requests to macerator and chest, then guest round trip" :
                      silver ? "Silver chest round trip" : "Mango pipe-fed chest round trip and macerator input"),
           "candidate_sha256",S_(slice(inputs,64)),"inputs",S_(hash(inputs)),"aero",B(aero),
           "arms",arms,"verdict",S_(status(result)));
}
