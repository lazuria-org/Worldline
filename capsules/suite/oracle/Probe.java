package worldline;

/** A development-only adapter. The implementation observes one row in the reviewed projection. */
public interface Probe {
    String projection();
    String observe(String input) throws Exception;
}
