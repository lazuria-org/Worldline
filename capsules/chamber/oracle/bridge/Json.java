package wl;

import java.util.*;
import java.util.regex.Pattern;

/** Strict JSON at the evidence boundary. Preserve insertion order for scenario axes. */
class Json {
  static class Obj extends LinkedHashMap<String, Object> {
    private static final long serialVersionUID = 1L;

    Obj with(String k, Object v) {
      put(k, v);
      return this;
    }

    Obj copy() {
      var out = new Obj();
      out.putAll(this);
      return out;
    }

    Object v(String k) {
      require(containsKey(k), "missing " + k);
      return get(k);
    }

    String s(String k) {
      return (String) v(k);
    }

    int n(String k) {
      return Math.toIntExact(num(v(k)));
    }

    boolean b(String k) {
      return Boolean.TRUE.equals(get(k));
    }

    Obj o(String k) {
      return (Obj) v(k);
    }

    List<Object> a(String k) {
      return list(v(k));
    }

    List<Obj> rows(String k) {
      return a(k).stream().map(Obj.class::cast).toList();
    }

    List<String> strings(String k) {
      return a(k).stream().map(String.class::cast).toList();
    }
  }

  static Obj obj(Object... values) {
    var out = new Obj();
    for (int i = 0; i < values.length; i += 2) out.put((String) values[i], values[i + 1]);
    return out;
  }

  @SuppressWarnings("unchecked")
  static List<Object> list(Object x) {
    return (List<Object>) x;
  }

  static long num(Object x) {
    require(x instanceof Integer || x instanceof Long, "integer required");
    return ((Number) x).longValue();
  }

  static void require(boolean ok, String why) {
    if (!ok) throw new IllegalArgumentException(why);
  }

  static String json(Object o) {
    return format(o, false);
  }

  static String canonical(Object o) {
    return format(o, true);
  }

  private static String format(Object o, boolean sort) {
    var out = new StringBuilder();
    write(o, out, sort, false, -1);
    return out.toString();
  }

  private static void quote(String s, StringBuilder out) {
    out.append('"');
    for (int i = 0; i < s.length(); i++) {
      char c = s.charAt(i);
      switch (c) {
        case '"', '\\' -> out.append('\\').append(c);
        case '\b' -> out.append("\\b");
        case '\f' -> out.append("\\f");
        case '\n' -> out.append("\\n");
        case '\r' -> out.append("\\r");
        case '\t' -> out.append("\\t");
        default -> {
          if (c < 32 || c > 126) out.append("\\u").append(HexFormat.of().toHexDigits(c));
          else out.append(c);
        }
      }
    }
    out.append('"');
  }

  static String spaced(Object v, boolean sort) {
    var out = new StringBuilder();
    write(v, out, sort, true, -1);
    return out.toString();
  }

  static String pretty(Object v) {
    var out = new StringBuilder();
    write(v, out, false, true, 0);
    return out.toString();
  }

  static void indent(StringBuilder out, int depth) {
    if (depth >= 0) out.append('\n').append("  ".repeat(depth));
  }

  private static void write(Object v, StringBuilder out, boolean sort, boolean spaced, int depth) {
    int child = depth < 0 ? -1 : depth + 1;
    switch (v) {
      case null -> out.append("null");
      case String s -> quote(s, out);
      case Number n -> {
        require(Double.isFinite(n.doubleValue()), "nonfinite number");
        out.append(n);
      }
      case Boolean b -> out.append(b);
      case Map<?, ?> map -> {
        out.append('{');
        boolean first = true;
        var keys = new ArrayList<>(map.keySet());
        if (sort) keys.sort(Comparator.comparing(Object::toString));
        for (var k : keys) {
          if (!first) out.append(spaced && depth < 0 ? ", " : ",");
          indent(out, child);
          first = false;
          quote(k.toString(), out);
          out.append(spaced ? ": " : ":");
          write(map.get(k), out, sort, spaced, child);
        }
        if (!first) indent(out, depth);
        out.append('}');
      }
      case Iterable<?> items -> {
        out.append('[');
        boolean first = true;
        for (var item : items) {
          if (!first) out.append(spaced && depth < 0 ? ", " : ",");
          indent(out, child);
          first = false;
          write(item, out, sort, spaced, child);
        }
        if (!first) indent(out, depth);
        out.append(']');
      }
      default -> throw new IllegalArgumentException("cannot encode " + v.getClass());
    }
  }

  static Object parse(String text) {
    var parser = new Parser(text);
    Object value = parser.value(0);
    parser.space();
    require(parser.i == text.length(), "trailing JSON data");
    return value;
  }

  private static final class Parser {
    final String s;
    int i;

    Parser(String s) {
      this.s = s;
    }

    void space() {
      while (i < s.length() && " \t\n\r".indexOf(s.charAt(i)) >= 0) i++;
    }

    boolean take(char c) {
      space();
      if (i >= s.length() || s.charAt(i) != c) return false;
      i++;
      return true;
    }

    String string() {
      require(take('"'), "expected string");
      int begin = i;
      StringBuilder b = null;
      while (true) {
        char c = s.charAt(i++);
        if (c == '"')
          return b == null ? s.substring(begin, i - 1) : b.append(s, begin, i - 1).toString();
        require(c >= 32, "control in string");
        if (c != '\\') continue;
        if (b == null) b = new StringBuilder();
        b.append(s, begin, i - 1);
        char escape = s.charAt(i++);
        if (escape == 'u') {
          for (int k = i; k < i + 4; k++)
            require(HexFormat.isHexDigit(s.charAt(k)), "invalid unicode escape");
          b.append((char) Integer.parseInt(s, i, i + 4, 16));
          i += 4;
        } else {
          int k = "\"\\/bfnrt".indexOf(escape);
          require(k >= 0, "invalid escape");
          b.append("\"\\/\b\f\n\r\t".charAt(k));
        }
        begin = i;
      }
    }

    static final Pattern NUMBER =
        Pattern.compile("-?(0|[1-9][0-9]*)(\\.[0-9]+)?([Ee][+-]?[0-9]+)?");

    Object value(int depth) {
      require(depth < 300, "JSON too deep");
      space();
      if (take('{')) {
        var o = obj();
        if (!take('}')) {
          do {
            String key = string();
            require(!o.containsKey(key) && take(':'), "duplicate or invalid key " + key);
            o.put(key, value(depth + 1));
          } while (take(','));
          require(take('}'), "unclosed object");
        }
        return o;
      }
      if (take('[')) {
        List<Object> a = new ArrayList<>();
        if (!take(']')) {
          do {
            a.add(value(depth + 1));
          } while (take(','));
          require(take(']'), "unclosed array");
        }
        return a;
      }
      if (s.charAt(i) == '"') return string();
      if (s.startsWith("null", i)) {
        i += 4;
        return null;
      }
      if (s.startsWith("true", i)) {
        i += 4;
        return true;
      }
      if (s.startsWith("false", i)) {
        i += 5;
        return false;
      }
      var m = NUMBER.matcher(s).region(i, s.length());
      require(m.lookingAt(), "invalid JSON at " + i);
      i = m.end();
      if (m.group(2) != null || m.group(3) != null) {
        double x = Double.parseDouble(m.group());
        require(Double.isFinite(x), "invalid number");
        return x;
      }
      long n = Long.parseLong(m.group());
      if (n == (int) n) return (int) n;
      return n;
    }
  }
}
