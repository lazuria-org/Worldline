/* Either button, all valid stack pairs. Conservation is checked separately
 * for every item and metadata pair represented on entry. */
extern unsigned any(void);
extern _Bool choice(void);
static unsigned amount(stack s, stack what) {
  return s.kind == what.kind && s.meta == what.meta ? s.count : 0;
}

int main(void) {
  stack a = {any(), any(), any()}, b = {any(), any(), any()};
  __CPROVER_assume(a.count <= LIMIT && b.count <= LIMIT);
  stack slot = a, hand = b;
  click(&slot, &hand, choice());
  __CPROVER_assert(slot.count <= LIMIT && hand.count <= LIMIT, "stack limit");
  __CPROVER_assert(slot.count + hand.count == a.count + b.count, "total quantity");
  __CPROVER_assert(amount(slot, a) + amount(hand, a) == a.count + amount(b, a), "slot kind");
  __CPROVER_assert(amount(slot, b) + amount(hand, b) == b.count + amount(a, b), "hand kind");
}
