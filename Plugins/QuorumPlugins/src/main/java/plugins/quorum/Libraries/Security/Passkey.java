package plugins.quorum.Libraries.Security;

import java.io.ByteArrayOutputStream;
import java.math.BigInteger;
import java.nio.charset.StandardCharsets;
import java.security.GeneralSecurityException;
import java.security.KeyFactory;
import java.security.MessageDigest;
import java.security.PublicKey;
import java.security.SecureRandom;
import java.security.Signature;
import java.security.spec.X509EncodedKeySpec;
import java.util.Arrays;
import java.util.Base64;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * The Java half of Libraries.Security.Passkey. It checks, on a server, what a
 * browser and a person's device send back when a passkey is added or used.
 *
 * <p>The rules come from Web Authentication Level 3, the standard for passkeys:
 * https://www.w3.org/TR/webauthn-3/. Section 7.1 is adding a passkey, and
 * section 7.2 is signing in. Where a comment below gives a section number, it is
 * from that document.
 *
 * <p><b>What arrives.</b> There are three pieces, each a block of bytes sent as
 * Base64 text:
 * <ul>
 * <li>Browser data (the standard's clientDataJSON): short JSON text in which the
 * browser writes down the kind of request, the challenge, and the website the
 * person was really on.</li>
 * <li>Device data (authenticatorData): bytes from the phone, computer, or
 * security key. They name the website, say whether the person was checked, and,
 * for a new passkey, hold the public key.</li>
 * <li>Signature: made by the device's private key over the device data followed
 * by the SHA-256 hash of the browser data. Changing either one breaks it. Only
 * a sign-in has this.</li>
 * </ul>
 *
 * <p><b>How the device data is laid out</b> (section 6.1). Positions count from 0:
 * <pre>
 *   0 to 31   SHA-256 hash of the website's name, such as www.example.com
 *   32        flags: eight yes-or-no answers, one in each bit
 *   33 to 36  counter: how many times it was used, largest byte first
 *
 *   Then, only for a new passkey:
 *   37 to 52  the model of the device. We skip it, since it isn't proof.
 *   53 to 54  how many bytes long the identifier is, largest byte first
 *   55 on     the identifier, and then the public key
 * </pre>
 *
 * <p><b>If anything is wrong, refuse.</b> All of this comes from outside, so any
 * of it may be missing, damaged, or an attack. Each check calls require, which
 * stops at the first problem. CheckNew and CheckSignIn turn that, and any error
 * Java raises, into false. Nothing returns true until every check has passed.
 *
 * <p><b>Null always fails.</b> Undefined text in Quorum arrives here as null, such
 * as a form field that was never sent. SetAddress, Load, checkBrowserData, and
 * fromBase64 each handle it, so it is refused with a reason.
 *
 * <p><b>What isn't here.</b> The maker's certificate (attestation) isn't checked,
 * so we can't tell what brand of device was used. The website has to make sure
 * each challenge is used once and that the passkey belongs to the right person.
 */
public class Passkey {
    /** The Quorum object this belongs to. Quorum sets it on every plugin. */
    public java.lang.Object me_ = null;

    /**
     * The addresses we accept. The first choice is https with a name that has at
     * least one dot. The second is http on localhost, for testing. Either can have
     * a port. Browsers write addresses in lower case with no slash at the end, and
     * we compare letter for letter, so other ways of writing one are refused.
     *
     * Groups 1 and 2 hold the name alone, for whichever choice matched. Quotes
     * and backslashes can't match, so it is safe to put the address inside the
     * JSON text that checkBrowserData builds.
     */
    private static final Pattern ADDRESS = Pattern.compile(
        "https://([a-z0-9-]+(?:\\.[a-z0-9-]+)+)(?::[0-9]{1,5})?|http://(localhost)(?::[0-9]{1,5})?");

    /** A challenge of ours: 32 random bytes, which are always 43 letters of Base64. */
    private static final Pattern CHALLENGE = Pattern.compile("[A-Za-z0-9_-]{43}");

    /**
     * The longest text we try to read, in letters. Real answers are a few hundred
     * letters, or about 2,000 with the longest identifier. This stops someone from
     * making the server work through something huge.
     */
    private static final int LONGEST_TEXT = 8192;

    /** The longest identifier the standard allows, in bytes (section 7.1). */
    private static final int LONGEST_IDENTIFIER = 1023;

    /*
     * Where each part of the device data starts. The drawing is in the comment at
     * the top of this class.
     */
    private static final int FLAGS_AT = 32;
    private static final int COUNTER_AT = 33;
    private static final int COUNTER_END = 37;
    private static final int IDENTIFIER_SIZE_AT = 53;
    private static final int IDENTIFIER_AT = 55;

    /*
     * The flags. Each is one bit of the byte at FLAGS_AT, so "flags & PERSON_HERE"
     * is 0 when the answer is no, and something else when it is yes. The names in
     * parentheses are the standard's.
     */
    /** Someone touched or approved it (UP, user present). */
    private static final int PERSON_HERE = 0x01;
    /** The device checked who, with a fingerprint, face, or PIN (UV, user verified). */
    private static final int PERSON_CHECKED = 0x04;
    /** The passkey can be copied to other devices (BE, backup eligible). */
    private static final int CAN_SYNC = 0x08;
    /** The passkey has been copied (BS, backup state). */
    private static final int HAS_SYNCED = 0x10;
    /** A new passkey comes after the counter (AT, attested credential data). */
    private static final int HAS_NEW_KEY = 0x40;
    /** Optional extra information comes at the end (ED, extension data). We ignore it. */
    private static final int HAS_EXTRAS = 0x80;

    /*
     * How a device writes a public key.
     *
     * A device sends its public key in a format called COSE, which is a small
     * table written in CBOR, a compact relative of JSON. The standard makes every
     * device write the table in the same order, in the shortest way. For the two
     * kinds of key we accept, everything except the key's own numbers is therefore
     * always the same bytes. We check for those exact bytes and copy out the
     * numbers between them, instead of including a general CBOR reader, which
     * would be more code for an attacker to find a mistake in.
     *
     * ES256 is an elliptic curve key. Its public key is one point on a curve,
     * given as two numbers of 32 bytes each, x and y:
     *
     *   ES256_START, x, ES256_MIDDLE, y        10 + 32 + 3 + 32 = 77 bytes
     *
     * RS256 is an RSA key. Its public key is one long number of 256 bytes (2048
     * bits), called the modulus, and a short one, the exponent, which is 65537:
     *
     *   RS256_START, modulus, RS256_END        11 + 256 + 5 = 272 bytes
     */

    /**
     * a5 = a table with 5 entries. 01 02 = the key type is elliptic curve. 03 26 =
     * the method is ES256. 20 01 = the curve is P-256. 21 58 20 = x comes next, and
     * is 32 bytes.
     */
    private static final byte[] ES256_START = fromHex("a5010203262001215820");
    /** 22 58 20 = y comes next, and is 32 bytes. */
    private static final byte[] ES256_MIDDLE = fromHex("225820");
    private static final int ES256_NUMBER = 32;
    private static final int ES256_SIZE = 77;

    /**
     * a4 = a table with 4 entries. 01 03 = the key type is RSA. 03 39 01 00 = the
     * method is RS256. 20 59 01 00 = the modulus comes next, and is 256 bytes.
     */
    private static final byte[] RS256_START = fromHex("a401030339010020590100");
    /** 21 43 01 00 01 = the exponent is 3 bytes, and is 65537. */
    private static final byte[] RS256_END = fromHex("2143010001");
    private static final int RS256_NUMBER = 256;
    private static final int RS256_SIZE = 272;

    /*
     * How Java reads a public key.
     *
     * Java doesn't read COSE. It reads a format called X.509 SubjectPublicKeyInfo,
     * which holds the same numbers with different bytes around them. Those bytes
     * are always the same for these two kinds of key too, so we can write them
     * around the numbers:
     *
     *   ES256_JAVA_START, x, y
     *   RS256_JAVA_START, modulus, RS256_JAVA_END
     */

    /** Says "an elliptic curve key on P-256". The last byte, 04, says x and y both follow. */
    private static final byte[] ES256_JAVA_START = fromHex("3059301306072a8648ce3d020106082a8648ce3d03010703420004");
    /** Says "an RSA key", then that a number of 256 bytes follows. The last 00 marks it as positive. */
    private static final byte[] RS256_JAVA_START = fromHex("30820122300d06092a864886f70d01010105000382010f003082010a0282010100");
    /** Says "a number of 3 bytes, which is 65537". */
    private static final byte[] RS256_JAVA_END = fromHex("0203010001");

    /*
     * The curve that ES256 uses, P-256. A point (x, y) is on it when
     *
     *   y * y = x * x * x - 3 * x + CURVE_B        (all modulo CURVE_P)
     *
     * "Modulo CURVE_P" means divide by CURVE_P and keep only the remainder. Both
     * numbers are fixed parts of the curve, published by NIST in SP 800-186. They
     * aren't secret, and they aren't settings.
     *
     * These are BigInteger because they are 256 bits long, about 77 digits. Java's
     * largest ordinary whole number, long, holds 64 bits. BigInteger holds whole
     * numbers of any size, and its arithmetic is exact. The 16 says the text is in
     * hexadecimal.
     */

    /** The number that all arithmetic on the curve wraps around at. It is a prime. */
    private static final BigInteger CURVE_P = new BigInteger("ffffffff00000001000000000000000000000000ffffffffffffffffffffffff", 16);
    /** The fixed number at the end of the curve's equation. */
    private static final BigInteger CURVE_B = new BigInteger("5ac635d8aa3a93e7b3ebbd55769886bc651d06b0cc53b0f63bce3c3e27d2604b", 16);

    /** The kinds of key, as GetPublicKey writes them before the key itself. */
    private static final String ES256 = "ES256:";
    private static final String RS256 = "RS256:";

    /** The whole address, such as https://www.example.com, or empty if it isn't set. */
    private String address = "";
    /** Only the name from the address, such as www.example.com. */
    private String site = "";

    /* The passkey, from either Load or a CheckNew that returned true. */
    private String identifier = "";
    private String publicKey = "";
    private int counter = 0;
    private boolean canSync = false;

    /** Why the last check was refused, or empty if it wasn't. */
    private String problem = "";

    /**
     * Stops a check at the first thing that is wrong. The message is what
     * GetProblem returns. It never leaves this class.
     */
    private static class Refused extends Exception {
        Refused(String why) {
            super(why);
        }
    }

    /**
     * Sets the website's address. If it isn't one we accept, the address is
     * cleared, not left as it was, so later checks are refused instead of using
     * an old address by mistake.
     */
    public boolean SetAddress(String address) {
        Matcher matcher = ADDRESS.matcher(address == null ? "" : address);
        if (!matcher.matches()) {
            this.address = "";
            this.site = "";
            return false;
        }
        this.address = address;
        // Group 1 is the name after https, and group 2 is localhost. Only the one
        // that matched has a value.
        this.site = matcher.group(1) != null ? matcher.group(1) : matcher.group(2);
        return true;
    }

    public String GetSite() {
        return site;
    }

    /**
     * Makes 32 random bytes. The standard asks for at least 16 (section 13.4.3).
     * SecureRandom is Java's generator for security. Unlike Random, its results
     * can't be worked out from earlier ones.
     */
    public String GenerateChallenge() {
        byte[] random = new byte[32];
        new SecureRandom().nextBytes(random);
        return toBase64(random);
    }

    /**
     * Remembers a saved passkey. CheckSignIn does all of the checking. Null becomes
     * empty text, which CheckSignIn refuses, so that a null here can never match a
     * null from the browser.
     */
    public void Load(String identifier, String publicKey, int counter, boolean canSync) {
        this.identifier = identifier == null ? "" : identifier;
        this.publicKey = publicKey == null ? "" : publicKey;
        this.counter = counter;
        this.canSync = canSync;
    }

    public String GetIdentifier() {
        return identifier;
    }

    public String GetPublicKey() {
        return publicKey;
    }

    public int GetCounter() {
        return counter;
    }

    public boolean CanSync() {
        return canSync;
    }

    public String GetProblem() {
        return problem;
    }

    /**
     * Checks a new passkey, following section 7.1.
     *
     * <p>There is no signature to check here. A new passkey is only a public key
     * that someone offers. It becomes proof later, when a sign-in is signed with
     * the private key that matches it. That is why the website must already know
     * who the person is before it adds one.
     */
    public boolean CheckNew(String challenge, String browserData, String deviceData) {
        // Forget any earlier passkey first. If this one is refused, there is
        // nothing left over that could be saved by mistake.
        Load("", "", 0, false);
        try {
            checkBrowserData("webauthn.create", challenge, fromBase64(browserData));
            byte[] device = fromBase64(deviceData);
            int flags = checkDeviceData(device);
            require((flags & HAS_NEW_KEY) != 0 && device.length > IDENTIFIER_AT, "There is no new passkey in it");

            // Two bytes make one number, with the larger part first. Java's bytes
            // go from -128 to 127, so "& 0xff" turns each into 0 to 255. "<< 8"
            // multiplies the first by 256, and "|" adds the second.
            int size = ((device[IDENTIFIER_SIZE_AT] & 0xff) << 8) | (device[IDENTIFIER_SIZE_AT + 1] & 0xff);
            int keyAt = IDENTIFIER_AT + size;
            // The size comes from outside, so make sure that many bytes are there
            // before reading them.
            require(size > 0 && size <= LONGEST_IDENTIFIER && device.length > keyAt, "The identifier's size is wrong");

            byte[] name = Arrays.copyOfRange(device, IDENTIFIER_AT, keyAt);
            byte[] key = Arrays.copyOfRange(device, keyAt, device.length);
            String readableKey = convertPublicKey(key, (flags & HAS_EXTRAS) != 0);

            // Every check passed, so this is the first time anything is kept.
            Load(toBase64(name), readableKey, readCounter(device), (flags & CAN_SYNC) != 0);
            problem = "";
            return true;
        } catch (Refused | GeneralSecurityException | RuntimeException e) {
            return refuse(e);
        }
    }

    /**
     * Checks a sign-in with the passkey from Load, following section 7.2.
     *
     * <p>The signature is what proves the person has the private key. The other
     * checks make sure of what was signed: this challenge, on this website, with
     * the person there.
     */
    public boolean CheckSignIn(String challenge, String identifier, String browserData, String deviceData, String signature) {
        try {
            // If nothing was loaded, the identifier is empty, and that is refused
            // here too. Otherwise an empty one from the browser would match it.
            require(!this.identifier.isEmpty() && this.identifier.equals(identifier), "It is a different passkey from the one loaded");

            byte[] browser = fromBase64(browserData);
            checkBrowserData("webauthn.get", challenge, browser);
            byte[] device = fromBase64(deviceData);
            int flags = checkDeviceData(device);
            // Without a new key or extras, the data ends right after the counter.
            require((flags & (HAS_NEW_KEY | HAS_EXTRAS)) != 0 || device.length == COUNTER_END, "The device data is the wrong size");
            // Whether a passkey can sync is decided when it is made, and never
            // changes. If it did, this isn't the passkey that was saved.
            require(((flags & CAN_SYNC) != 0) == canSync, "Whether the passkey can sync has changed");

            checkSignature(device, browser, fromBase64(signature));

            // This comes after the signature, so the counter is known to be from
            // the device. A copy of a passkey counts separately from the original,
            // so sooner or later one of them repeats a number. Passkeys that don't
            // count always say 0, which can't tell us anything, so it is allowed.
            int newCounter = readCounter(device);
            require((newCounter == 0 && counter == 0) || newCounter > counter, "The counter didn't go up, so there may be a copy of this passkey");

            counter = newCounter;
            problem = "";
            return true;
        } catch (Refused | GeneralSecurityException | RuntimeException e) {
            return refuse(e);
        }
    }

    /**
     * Checks what the browser wrote down: the kind of request, the challenge, the
     * website's address, and that the page wasn't inside another website's page.
     *
     * <p>Browsers must write these four first, in this order, with no spaces, so
     * we build the text we expect and compare it with the start of what came. This
     * is the standard's "limited verification algorithm" (section 5.8.1.2), and it
     * means we don't need a JSON reader. It looks like this, all on one line:
     * <pre>
     *   {"type":"webauthn.get","challenge":"tuGTRf...","origin":"https://www.example.com","crossOrigin":false}
     * </pre>
     *
     * @param type webauthn.create for a new passkey, or webauthn.get for a
     *     sign-in. Checking it stops an answer to one from being used as the other.
     */
    private void checkBrowserData(String type, String challenge, byte[] browser) throws Refused {
        require(!address.isEmpty(), "The website's address isn't set");
        // An empty or odd challenge means a mistake in the website. Stop here so
        // that it can't match an answer that has the same mistake in it.
        require(challenge != null && CHALLENGE.matcher(challenge).matches(), "The challenge isn't one of ours");

        byte[] expected = ("{\"type\":\"" + type
            + "\",\"challenge\":\"" + challenge
            + "\",\"origin\":\"" + address
            + "\",\"crossOrigin\":false").getBytes(StandardCharsets.UTF_8);

        // After that must come the end of the table, or a comma and more entries,
        // which browsers may add. Anything else could change what we just read.
        require(browser.length > expected.length
            && MessageDigest.isEqual(expected, Arrays.copyOf(browser, expected.length))
            && (browser[expected.length] == '}' || browser[expected.length] == ','),
            "The challenge, the website, or the kind of request is wrong");
    }

    /**
     * Checks the parts of the device data that new passkeys and sign-ins share,
     * and returns the flags.
     */
    private int checkDeviceData(byte[] device) throws Refused, GeneralSecurityException {
        require(device.length >= COUNTER_END, "The device data is too short");
        // The device names the website by the SHA-256 hash of its name, so hash
        // ours and compare them.
        byte[] ourSite = sha256(site.getBytes(StandardCharsets.UTF_8));
        require(MessageDigest.isEqual(ourSite, Arrays.copyOf(device, ourSite.length)), "The passkey is for another website");

        int flags = device[FLAGS_AT] & 0xff;
        require((flags & PERSON_HERE) != 0, "No one approved it on the device");
        require((flags & PERSON_CHECKED) != 0, "The device didn't check who was there");
        // The standard says these two can't disagree this way.
        require((flags & CAN_SYNC) != 0 || (flags & HAS_SYNCED) == 0, "The device says the passkey was copied, but that it can't be");
        return flags;
    }

    /**
     * Checks that the loaded passkey's private key signed this. The device signs
     * the device data followed by the SHA-256 hash of the browser data, so we
     * give Java the same bytes in the same order.
     */
    private void checkSignature(byte[] device, byte[] browser, byte[] signature) throws Refused, GeneralSecurityException {
        boolean isES256 = publicKey.startsWith(ES256);
        require(isES256 || publicKey.startsWith(RS256), "The saved public key is a kind we don't accept");

        // Java has its own names for these: EC and ECDSA for ES256, and RSA for
        // RS256. The method comes from what we saved, never from the browser, so
        // no one can ask for a weaker one.
        byte[] savedKey = fromBase64(publicKey.substring(ES256.length()));
        PublicKey key = KeyFactory.getInstance(isES256 ? "EC" : "RSA").generatePublic(new X509EncodedKeySpec(savedKey));
        Signature checker = Signature.getInstance(isES256 ? "SHA256withECDSA" : "SHA256withRSA");
        checker.initVerify(key);
        checker.update(device);
        checker.update(sha256(browser));
        require(checker.verify(signature), "The signature is wrong");
    }

    /**
     * Reads the counter, which is four bytes with the largest first. It can be as
     * large as 4,294,967,295, but Quorum's integer stops at 2,147,483,647. Past
     * that, the value turns negative here, and is refused instead of being wrong.
     */
    private static int readCounter(byte[] device) throws Refused {
        // BigInteger is used here only because it can read several bytes as one
        // number.
        int value = new BigInteger(Arrays.copyOfRange(device, COUNTER_AT, COUNTER_END)).intValue();
        require(value >= 0, "The counter is too large");
        return value;
    }

    /**
     * Turns the public key a device sent into the text that GetPublicKey returns:
     * the kind of key, then the key in the form Java reads, in Base64.
     *
     * @param key the public key as the device wrote it, and anything after it
     * @param hasExtras whether extra information comes after the key. If it does,
     *     there can be more bytes, and we leave them alone. If not, the key must be
     *     the last thing there.
     */
    private static String convertPublicKey(byte[] key, boolean hasExtras) throws Refused {
        // ES256: check the fixed bytes before x, and the ones between x and y.
        int xAt = ES256_START.length;
        int middleAt = xAt + ES256_NUMBER;
        int yAt = middleAt + ES256_MIDDLE.length;
        if (hasBytesAt(key, 0, ES256_START) && hasBytesAt(key, middleAt, ES256_MIDDLE)) {
            require(key.length == ES256_SIZE || (hasExtras && key.length > ES256_SIZE), "The public key is the wrong size");
            byte[] x = Arrays.copyOfRange(key, xAt, middleAt);
            byte[] y = Arrays.copyOfRange(key, yAt, ES256_SIZE);
            require(isOnCurve(x, y), "The public key isn't a real one");
            return ES256 + toBase64(join(ES256_JAVA_START, x, y));
        }

        // RS256: check the fixed bytes before and after the modulus.
        int modulusAt = RS256_START.length;
        int endAt = modulusAt + RS256_NUMBER;
        if (hasBytesAt(key, 0, RS256_START) && hasBytesAt(key, endAt, RS256_END)) {
            require(key.length == RS256_SIZE || (hasExtras && key.length > RS256_SIZE), "The public key is the wrong size");
            byte[] modulus = Arrays.copyOfRange(key, modulusAt, endAt);
            // A real 2048-bit modulus uses its highest bit, or it would be shorter
            // and weaker. It is also odd, since it is two large primes multiplied.
            boolean isFullSize = (modulus[0] & 0x80) != 0;
            boolean isOdd = (modulus[RS256_NUMBER - 1] & 1) != 0;
            require(isFullSize && isOdd, "The public key isn't a real one");
            return RS256 + toBase64(join(RS256_JAVA_START, modulus, RS256_JAVA_END));
        }
        throw new Refused("The public key is a kind we don't accept");
    }

    /**
     * Returns whether x and y are a point on the curve ES256 uses. The math behind
     * ES256 is only safe for points on its curve, and not every version of Java
     * checks this, so we do.
     *
     * <p>This works out both sides of the curve's equation, which is in the comment
     * on CURVE_P, and compares them.
     */
    private static boolean isOnCurve(byte[] xBytes, byte[] yBytes) {
        // The 1 says the number is positive. Without it, BigInteger would read a
        // number whose first bit is 1 as negative.
        BigInteger x = new BigInteger(1, xBytes);
        BigInteger y = new BigInteger(1, yBytes);
        // Both have to be less than CURVE_P, since they are remainders.
        if (x.compareTo(CURVE_P) >= 0 || y.compareTo(CURVE_P) >= 0) {
            return false;
        }
        BigInteger left = y.multiply(y).mod(CURVE_P);
        BigInteger right = x.multiply(x).multiply(x)
            .subtract(x.multiply(BigInteger.valueOf(3)))
            .add(CURVE_B)
            .mod(CURVE_P);
        return left.equals(right);
    }

    /**
     * Records why a check failed, and returns false. Java's own errors, such as
     * text that isn't Base64, get one general message, because theirs can repeat
     * part of what was sent.
     */
    private boolean refuse(Exception e) {
        problem = e instanceof Refused ? e.getMessage() : "Part of it couldn't be read";
        return false;
    }

    /** Goes on if something is true, and otherwise stops the check with a reason. */
    private static void require(boolean isGood, String otherwise) throws Refused {
        if (!isGood) {
            throw new Refused(otherwise);
        }
    }

    /** Returns whether all has exactly these bytes, starting at start. False if it is too short. */
    private static boolean hasBytesAt(byte[] all, int start, byte[] expected) {
        return all.length >= start + expected.length
            && Arrays.equals(Arrays.copyOfRange(all, start, start + expected.length), expected);
    }

    /** Puts several blocks of bytes together, one after another. */
    private static byte[] join(byte[]... parts) {
        ByteArrayOutputStream all = new ByteArrayOutputStream();
        for (byte[] part : parts) {
            all.write(part, 0, part.length);
        }
        return all.toByteArray();
    }

    /**
     * Returns the SHA-256 hash of some bytes: 32 bytes that stand for them. No one
     * knows a way to find different bytes with the same hash.
     */
    private static byte[] sha256(byte[] value) throws GeneralSecurityException {
        return MessageDigest.getInstance("SHA-256").digest(value);
    }

    /**
     * Writes bytes as text, in the Base64 made for web addresses. It uses - and _
     * where ordinary Base64 uses + and /, and has no = at the end. Browsers write
     * challenges this way too, so ours must match.
     */
    private static String toBase64(byte[] value) {
        return Base64.getUrlEncoder().withoutPadding().encodeToString(value);
    }

    /**
     * Reads text written as above. Java raises an IllegalArgumentException if it
     * isn't Base64, which CheckNew and CheckSignIn refuse.
     */
    private static byte[] fromBase64(String value) throws Refused {
        require(value != null && !value.isEmpty() && value.length() <= LONGEST_TEXT, "Part of it is missing or too long");
        return Base64.getUrlDecoder().decode(value);
    }

    /**
     * Turns hexadecimal into bytes, two digits for each. It is only for the fixed
     * values at the top of this class, never for anything from outside.
     */
    private static byte[] fromHex(String digits) {
        byte[] value = new byte[digits.length() / 2];
        for (int i = 0; i < value.length; i++) {
            value[i] = (byte) Integer.parseInt(digits.substring(2 * i, 2 * i + 2), 16);
        }
        return value;
    }
}
