package wl;

/** Fixed integer-seed MT19937 sequence for replaying previously generated situations. */
final class Draw {
  final int[] state = new int[624];
  int pos = 624;

  Draw(long seed) {
    long x = Math.abs(seed);
    int[] key = x >>> 32 == 0 ? new int[] {(int) x} : new int[] {(int) x, (int) (x >>> 32)};
    state[0] = 19650218;
    for (int i = 1; i < 624; i++) state[i] = 1812433253 * mix(i) + i;
    int i = 1;
    for (int k = 0; k < 624; k++) {
      int j = k % key.length;
      state[i] = (state[i] ^ mix(i) * 1664525) + key[j] + j;
      if (++i == 624) {
        state[0] = state[623];
        i = 1;
      }
    }
    for (int k = 0; k < 623; k++) {
      state[i] = (state[i] ^ mix(i) * 1566083941) - i;
      if (++i == 624) {
        state[0] = state[623];
        i = 1;
      }
    }
    state[0] = Integer.MIN_VALUE;
  }

  int mix(int i) {
    int x = state[i - 1];
    return x ^ (x >>> 30);
  }

  int word() {
    if (pos == 624) {
      for (int i = 0; i < 624; i++) {
        int y = (state[i] & 0x80000000) | (state[(i + 1) % 624] & 0x7fffffff);
        state[i] = state[(i + 397) % 624] ^ (y >>> 1) ^ ((y & 1) == 1 ? 0x9908b0df : 0);
      }
      pos = 0;
    }
    int n = state[pos++];
    n ^= n >>> 11;
    n ^= (n << 7) & 0x9d2c5680;
    n ^= (n << 15) & 0xefc60000;
    return n ^ (n >>> 18);
  }

  int below(int n) {
    if (n <= 0) throw new IllegalArgumentException("empty range");
    int r;
    do {
      r = word() >>> Integer.numberOfLeadingZeros(n);
    } while (r >= n);
    return r;
  }

  boolean chance(double p) {
    return ((word() >>> 5) * 67108864.0 + (word() >>> 6)) / 9007199254740992.0 < p;
  }

  int pick(int... values) {
    return values[below(values.length)];
  }
}
