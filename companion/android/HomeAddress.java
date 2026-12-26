package local.couch.companion;

import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Only decimal RFC1918 addresses, with one optional TCP port. */
final class HomeAddress {
    private static final Pattern VALUE = Pattern.compile(
        "(?:http://)?([0-9]{1,3})\\.([0-9]{1,3})\\.([0-9]{1,3})\\.([0-9]{1,3})(?::([0-9]{1,5}))?/?",
        Pattern.CASE_INSENSITIVE);

    static String origin(String input) {
        if (input == null || input.length() > 44) return null;
        Matcher match = VALUE.matcher(input.trim());
        if (!match.matches()) return null;
        int[] bytes = new int[4];
        for (int i=0; i<4; i++) {
            String part = match.group(i+1);
            if (part.length() > 1 && part.startsWith("0")) return null;
            bytes[i] = Integer.parseInt(part);
            if (bytes[i] > 255) return null;
        }
        if (!(bytes[0] == 10 || (bytes[0] == 192 && bytes[1] == 168) ||
            (bytes[0] == 172 && bytes[1] >= 16 && bytes[1] <= 31))) return null;
        int port = match.group(5) == null ? 4173 : Integer.parseInt(match.group(5));
        if (port < 1 || port > 65535) return null;
        return "http://" + bytes[0] + "." + bytes[1] + "." + bytes[2] + "." + bytes[3]
            + (port == 80 ? "" : ":" + port);
    }
}