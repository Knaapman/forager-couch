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
        String token = "abcdef0123456789ABCDEF01234567_-";
        String link = "http://192.168.1.23:4173/#pair=" + token;
        if (!link.equals(HomeAddress.invite(link))) throw new AssertionError("Invite");
        for (String bad : new String[]{null,link+"x",link+"&x",link.substring(0,link.length()-1),
                link.replace("192.168","8.8"),link.replace("4173","0"),link.replace("/#","/other#"),
                link.replace("http:","https:"),link.replace("192","user@192"),"http://10.1.2.3:4173/CouchCompanion.apk"})
            if (HomeAddress.invite(bad)!=null) throw new AssertionError("Bad QR");
        System.out.println("Private address and player QR checks passed.");
    }
}