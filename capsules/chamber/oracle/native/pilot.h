static bool report(J output) {
  puts(dump(output, JSON_INDENT(2)));
  need(!fflush(stdout) && !ferror(stdout), "output failed");
  return result == 0;
}
static J pilot(void) {
  bool live = flag("live");
  T capc = path(cap, "capc");
  T dirs[] = {path(root, "capsules/chamber"), path(cap, "examples/storage/capsules/transfer"),
              path(root, "capsules/slots"), path(root, "capsules/replay")};
  for (int i = 0; i < 4; i++) {
    result = run(L(S_(capc), S_("fast"), S_(dirs[i])), NULL, NULL, NULL, NULL);
    if (result)
      return NULL;
    if (i == 0 || i == 2)
      result = run(L(S_(capc), S_("shape"), S_(dirs[i]), S_("--quiet")), NULL, NULL, NULL, NULL);
    if (result)
      return NULL;
  }
  run_checks();
  result = 0;
  J rows = select_rows(false, 0, 0);
  if (!report(replay(live ? capture_rows(rows) : NULL, rows)) ||
      !report(evaluate(worker(O("rows", rows)), NULL)) || !report(regression()) || !report(coverage(NULL)))
    return NULL;
  set(flags, "calibrate", A());
  if (!report(mods_command()))
    return NULL;
  if (live && (!report(session_command(true)) || !report(persistence())))
    return NULL;
  if (eq(command, "gate")) {
    J cmd = L(S_(capc), S_("repo"), S_(root));
    if (flag("release"))
      add(cmd, S_("--release"));
    result = run(cmd, NULL, NULL, NULL, NULL);
  }
  return NULL;
}
