package local.couch.companion;
final class HomeAddressTest {
    private static void check(String given, String expected) {
        String actual = HomeAddress.origin(given);
        if (!java.util.Objects.equals(actual, expected))
            throw new AssertionError(given + " gave " + actual + " instead of " + expected);
    }
    public static void main(String[] args) {
        check("192.168.1.23", "http://192.168.1.23:4173");
        check("  http://192.168.1.23:4173/ ", "http://192.168.1.23:4173");
        check("10.0.0.5:80", "http://10.0.0.5");
        check("172.16.0.4:99", "http://172.16.0.4:99");
        check("172.31.5.241:65535", "http://172.31.5.241:65535");
        for (String invalid : new String[] { null, "", "localhost", "127.0.0.1", "192.169.1.42", "172.15.0.1",
            "172.32.0.2", "8.8.8.8", "192.168.1.256", "010.0.0.1", "192.168.0.1:0", "10.0.0.1:65536",
            "192.168.1.1:80@other", "192.168.0.12/host", "http://192.168.0.12.example.org",
            "file:///etc/hosts", "javascript:void(0)", "http://10.0.0.1?x", "https://10.0.0.1" })
            check(invalid, null);
        System.out.println("Private address checks passed.");
    }
}