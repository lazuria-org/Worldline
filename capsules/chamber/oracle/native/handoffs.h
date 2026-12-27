/* Input-only scheduling worker, linked to the existing transfer and slots capsules. */
#include <transfer/capsule.h>
static void move(unsigned *src, unsigned *dst) {
  need(*src <= 64 && *dst <= 64, "outside transfer contract");
  stacks r = transfer(*src, *dst, 64);
  *src = r.stock;
  *dst = r.held;
}
static J projection(J rows) {
  J cases = A();
  EACH(r, rows) {
    unsigned hand[2] = {num(chest, "items"), 0}, cursor[2] = {0}, stock = 0;
    int n = contend(r) ? 2 : 1;
    J obs = A();
    for (int stage = 0; stage < 7; stage++) {
      J p = A();
      for (int i = 0; i < n; i++) {
        if (stage == 1)
          move(hand + i, cursor + i);
        if (stage == 2 && !i)
          move(cursor + i, &stock);
        if (stage == 4 || (stage == 6 && !i))
          move(&stock, cursor + i);
        if (stage == 5)
          move(cursor + i, hand + i);
        if (!i || stage >= 3)
          add(p, pair(hand[i], cursor[i]));
      }
      add(obs, p);
    }
    add(cases, O("axes", r, "script", S_(script_key(r)), "observations", obs));
  }
  return suite(NULL, cases);
}
static J stack_text(unsigned n) {
  need(n <= 64, "invalid transfer");
  return S_(n ? fmt("4:%u:0", n) : "-");
}
static J frame(int tick, J stock, J players) {
  J snapshot = D();
  KEY(k, players) set(snapshot, k, clone(get(players, k)));
  return O("tick", N(tick), "chest", clone(stock), "players", snapshot);
}
static J play(T input, T fault) {
  J stock = copies(27, S_("-")), players = D(), frames = A();
  bool edge = false;
  EACH(line, split(input, "\n")) if (prefix(text(line), "@ ")) {
    J a = words(text(line));
    T op = strAt(a, 2), who = strAt(a, 3);
    J actors = eq(who, "0..1") ? words("0 1") : L(S_(who));
    int tick = integer(strAt(a, 1));
    if (eq(op, "login")) {
      EACH(k, actors) set(players, text(k), copies(41, S_("-")));
    } else if (eq(op, "eof"))
      json_object_del(players, who);
    else if (eq(op, "tp"))
      edge = ((int)strtod(strAt(a, 4), NULL) + 1) % 16 == 0;
    else if (eq(op, "pitem"))
      need(!json_array_set(field(players, who), 0, S_(join(sub(a, len(a) - 3, len(a)), ":"))),
           "missing slot");
    else if (eq(op, "chat") && eq(strAt(a, 4), "/save-all") && eq(fault, "loss"))
      stock = copies(27, S_("-"));
    else if (eq(op, "click")) {
      bool hot = eq(strAt(a, 4), "54");
      need(len(a) == 7 && (hot || eq(strAt(a, 4), "0")) && eq(strAt(a, 5), "0") && eq(strAt(a, 6), "0"),
           "unsupported click");
      if (tick == 30 || tick == 60)
        add(frames, frame(tick - 1, stock, players));
      T previous = strAt(stock, 0);
      for (int i = 0; i < len(actors); i++) {
        T k = strAt(actors, eq(fault, "order") && edge && tick == 60 ? len(actors) - i - 1 : i);
        J player = field(players, k);
        if (hot || tick == 69) {
          J st = step(concat(stock, player), hot ? 27 : 0);
          stock = sub(st, 0, 27);
          set(players, k, sub(st, 27, 68));
        } else {
          unsigned left = stack_count(tick == 60 && eq(fault, "stale") ? previous : strAt(stock, 0), true),
                   right = stack_count(strAt(player, 40), true);
          if (tick == 60)
            move(&left, &right);
          else
            move(&right, &left);
          need(!json_array_set(stock, 0, stack_text(left)) && !json_array_set(player, 40, stack_text(right)),
               "missing slot");
        }
      }
      add(frames, frame(tick, stock, players));
    }
  }
  return O("script", S_(hash(input)), "frames", frames);
}
static J work_inputs(J inputs) {
  if (get(inputs, "rows"))
    return projection(get(inputs, "rows"));
  J out = A();
  EACH(script_, field(inputs, "scripts")) add(out, play(text(script_), s(inputs, "fault")));
  return out;
}
static J worker(J inputs) {
  T f = scratch("inputs"), out = scratch("outputs");
  publish(f, inputs);
  need(!run(L(S_("timeout"), S_("30"), S_(env("WL_EXEC")), S_("_worker"), S_(f)), tmp, NULL, out, NULL),
       "handoff worker failed");
  return load(out);
}
