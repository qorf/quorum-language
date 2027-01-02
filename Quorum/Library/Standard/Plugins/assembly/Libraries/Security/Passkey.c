/*
    The system actions of Libraries.Security.Passkey. They check, on a server,
    what a browser and a person's device send back when a passkey is added or used.

    The rules come from Web Authentication Level 3, the standard for passkeys:
    https://www.w3.org/TR/webauthn-3/. Section 7.1 is adding a passkey, and 7.2 is
    signing in. The bytecode target's Passkey.java explains the three pieces that
    arrive: the browser data, the device data and the signature.

    BearSSL does the math for signatures and hashes. Each check gives back what is
    wrong, or 0 if nothing is, and the first problem ends the check.
*/
#include "SystemActions.h"
#include "BearSSL/inner.h"

/* The longest text that is read, in letters, which stops someone from making the
   server work through something huge. Four letters of Base64 hold three bytes. */
#define LONGEST_TEXT 8192
#define MOST_BYTES (LONGEST_TEXT / 4 * 3)

/* The longest identifier that the standard allows, in bytes. */
#define LONGEST_IDENTIFIER 1023

#define HASH_SIZE 32

/* A challenge is 32 random bytes, which are always 43 letters of Base64. */
#define CHALLENGE_BYTES 32
#define CHALLENGE_LETTERS 43

/* Where each part of the device data starts. The website's hash is first. */
#define FLAGS_AT 32
#define COUNTER_AT 33
#define COUNTER_END 37
#define IDENTIFIER_SIZE_AT 53
#define IDENTIFIER_AT 55

/* The bits of the device data's flags. */
#define PERSON_HERE 0x01
#define PERSON_CHECKED 0x04
#define CAN_SYNC 0x08
#define HAS_SYNCED 0x10
#define HAS_NEW_KEY 0x40
#define HAS_EXTRAS 0x80

/* A piece of a signature starts with what it is, and then its size. */
#define LIST_MARK 0x30
#define INTEGER_MARK 0x02
#define SMALLEST_LONG_SIZE 0x80

/* An ES256 key is two numbers of 32 bytes, x and y. An RS256 key is one of 256. */
#define CURVE_NUMBER_SIZE 32
#define MODULUS_SIZE 256

/* BearSSL wants this byte before x and y. */
#define BOTH_NUMBERS_MARK 0x04
#define POINT_SIZE (1 + 2 * CURVE_NUMBER_SIZE)

#define UNREADABLE "Part of it couldn't be read"
#define UNREAL_KEY "The public key isn't a real one"
#define WRONG_KEY_SIZE "The public key is the wrong size"
#define WRONG_REQUEST "The challenge, the website, or the kind of request is wrong"

/* How each kind of key starts as text. Both are the same size. */
#define ES256_NAME "ES256:"
#define RS256_NAME "RS256:"
#define KEY_NAME_SIZE 6

/*
    A device writes a public key in a format called COSE, and a saved key is in one
    called X.509. For these two kinds of key, everything except the key's own
    numbers is always the same bytes, so these are compared and copied instead of
    reading either format in general.
*/
static const unsigned char ES256_DEVICE_START[] = {0xa5, 0x01, 0x02, 0x03, 0x26, 0x20, 0x01, 0x21, 0x58, 0x20};
static const unsigned char ES256_DEVICE_MIDDLE[] = {0x22, 0x58, 0x20};
static const unsigned char RS256_DEVICE_START[] = {0xa4, 0x01, 0x03, 0x03, 0x39, 0x01, 0x00, 0x20, 0x59, 0x01, 0x00};
static const unsigned char RS256_DEVICE_END[] = {0x21, 0x43, 0x01, 0x00, 0x01};

/* The last byte is BOTH_NUMBERS_MARK. */
static const unsigned char ES256_SAVED_START[] = {
    0x30, 0x59, 0x30, 0x13, 0x06, 0x07, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01, 0x06,
    0x08, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07, 0x03, 0x42, 0x00, 0x04};
static const unsigned char RS256_SAVED_START[] = {
    0x30, 0x82, 0x01, 0x22, 0x30, 0x0d, 0x06, 0x09, 0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x01,
    0x05, 0x00, 0x03, 0x82, 0x01, 0x0f, 0x00, 0x30, 0x82, 0x01, 0x0a, 0x02, 0x82, 0x01, 0x01, 0x00};
static const unsigned char RS256_SAVED_END[] = {0x02, 0x03, 0x01, 0x00, 0x01};

/* Every RS256 passkey uses this as its second number: 65537. */
static const unsigned char RS256_EXPONENT[] = {0x01, 0x00, 0x01};

static const char BASE64_LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

typedef struct {
    int size;
    unsigned char values[MOST_BYTES];
} Bytes;

/* What a Passkey object keeps. Every text is there from the start, and empty if
   it isn't set. */
typedef struct {
    Text *address;
    /* Only the name from the address, such as www.example.com. */
    Text *site;
    Text *identifier;
    Text *publicKey;
    int counter;
    _Bool canSync;
    /* Why the last check was refused, or empty. */
    const char *problem;
} PasskeyState;

static PasskeyState *GetState(ObjectData *data) {
    if (data->reference == 0) {
        Text *empty = Quorum_Make_Text_Of_Size(0);
        KEEP_REFERENCE(keptEmpty, empty);
        PasskeyState *state = Quorum_Make_Searched(sizeof(PasskeyState));
        state->address = empty;
        state->site = empty;
        state->identifier = empty;
        state->publicKey = empty;
        state->problem = "";
        data->reference = state;
    }
    return data->reference;
}

/* ---- Random bytes that nobody can guess ---- */

#if defined(_WIN32)

/* Windows's C library has this one for security, unlike rand. */
int rand_s(unsigned int *value);

static _Bool FillWithRandom(unsigned char *bytes, int size) {
    for (int i = 0; i < size; i++) {
        unsigned int value;
        if (rand_s(&value) != 0) {
            return 0;
        }
        bytes[i] = (unsigned char) value;
    }
    return 1;
}

#elif defined(__wasm__)

/* Runtime.js has this. It returns false if there's no safe source. */
_Bool Quorum_Fill_With_Random(unsigned char *bytes, int size);

static _Bool FillWithRandom(unsigned char *bytes, int size) {
    return Quorum_Fill_With_Random(bytes, size);
}

#elif defined(__APPLE__) || defined(__ANDROID__)

void arc4random_buf(void *bytes, size_t size);

static _Bool FillWithRandom(unsigned char *bytes, int size) {
    arc4random_buf(bytes, size);
    return 1;
}

#else

int getentropy(void *bytes, size_t size);

static _Bool FillWithRandom(unsigned char *bytes, int size) {
    return getentropy(bytes, size) == 0;
}

#endif

/* ---- Base64, in the form for web addresses ---- */

static int GetBase64Value(int letter) {
    for (int i = 0; BASE64_LETTERS[i] != 0; i++) {
        if (letter == BASE64_LETTERS[i]) {
            return i;
        }
    }
    return -1;
}

/* Reads Base64 from a place in a text. It refuses anything unusual, but like the
   bytecode target, it allows the right number of = signs at the end. */
static const char *ReadBase64From(const Text *text, int start, Bytes *bytes) {
    int size = text == 0 ? 0 : text->size - start;
    if (size <= 0 || size > LONGEST_TEXT) {
        return "Part of it is missing or too long";
    }
    bytes->size = 0;
    const unsigned short *letters = text->pieces + start;
    unsigned int bits = 0;
    int count = 0;
    while (count < size) {
        int value = GetBase64Value(letters[count]);
        if (value < 0) {
            break;
        }
        bits = bits << 6 | (unsigned int) value;
        count++;
        /* Each letter after the first in a group of four finishes a byte. */
        int unused = 6 - 2 * ((count - 1) % 4);
        if (unused < 6) {
            bytes->values[bytes->size++] = (unsigned char) (bits >> unused);
        }
    }
    int inLastGroup = count % 4;
    int left = size - count;
    if (inLastGroup == 1 || (left != 0 && (inLastGroup == 0 || left != 4 - inLastGroup))) {
        return UNREADABLE;
    }
    for (int i = count; i < size; i++) {
        if (letters[i] != '=') {
            return UNREADABLE;
        }
    }
    return 0;
}

static const char *ReadBase64(const Text *text, Bytes *bytes) {
    return ReadBase64From(text, 0, bytes);
}

/* Writes bytes as Base64, after some plain letters such as "ES256:". */
static Text *WriteBase64(const char *start, const unsigned char *bytes, int size) {
    int startSize = (int) __builtin_strlen(start);
    Text *text = Quorum_Make_Text_Of_Size(startSize + (size * 4LL + 2) / 3);
    for (int i = 0; i < startSize; i++) {
        text->pieces[i] = (unsigned char) start[i];
    }
    for (int i = startSize; i < text->size; i++) {
        /* Where this letter's six bits start, and the two bytes they can be in. */
        int bit = (i - startSize) * 6;
        int place = bit / 8;
        int both = bytes[place] << 8 | (place + 1 < size ? bytes[place + 1] : 0);
        text->pieces[i] = (unsigned char) BASE64_LETTERS[both >> (10 - bit % 8) & 63];
    }
    return text;
}

/* ---- The website's address ---- */

static _Bool IsNameLetter(int letter) {
    return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') || letter == '-';
}

/* Finds whether a text has some plain letters at a place. */
static _Bool HasLettersAt(const Text *text, int start, const char *letters) {
    for (int i = 0; letters[i] != 0; i++) {
        if (start + i >= text->size || text->pieces[start + i] != (unsigned char) letters[i]) {
            return 0;
        }
    }
    return 1;
}

/* Finds where a website's name ends, or gives 0 if it isn't one. It needs at
   least one dot, with something on both sides. */
static int FindNameEnd(const Text *address, int start) {
    int dots = 0;
    int partStart = start;
    int i = start;
    for (; i < address->size && (IsNameLetter(address->pieces[i]) || address->pieces[i] == '.'); i++) {
        if (address->pieces[i] == '.') {
            if (i == partStart) {
                return 0;
            }
            dots++;
            partStart = i + 1;
        }
    }
    return dots > 0 && i > partStart ? i : 0;
}

/* Finds whether the rest of an address is nothing, or a port such as :8080. */
static _Bool IsPortOrEnd(const Text *address, int start) {
    if (start == address->size) {
        return 1;
    }
    int digits = address->size - start - 1;
    if (address->pieces[start] != ':' || digits < 1 || digits > 5) {
        return 0;
    }
    for (int i = start + 1; i < address->size; i++) {
        if (address->pieces[i] < '0' || address->pieces[i] > '9') {
            return 0;
        }
    }
    return 1;
}

/* Finds the website's name in an address. It can be https with a name that has a
   dot, or http with localhost, for testing. */
static _Bool FindSite(const Text *address, int *start, int *end) {
    if (HasLettersAt(address, 0, "http://localhost")) {
        *start = (int) __builtin_strlen("http://");
        *end = (int) __builtin_strlen("http://localhost");
    } else if (HasLettersAt(address, 0, "https://")) {
        *start = (int) __builtin_strlen("https://");
        *end = FindNameEnd(address, *start);
    } else {
        return 0;
    }
    return *end != 0 && IsPortOrEnd(address, *end);
}

/* ---- What the browser wrote ---- */

/* Finds whether the next bytes are these letters, and moves past them. */
static _Bool TakeLetters(const Bytes *bytes, int *place, const char *letters) {
    for (; *letters != 0; letters++, (*place)++) {
        if (*place >= bytes->size || bytes->values[*place] != (unsigned char) *letters) {
            return 0;
        }
    }
    return 1;
}

static _Bool TakeText(const Bytes *bytes, int *place, const Text *text) {
    for (int i = 0; i < text->size; i++, (*place)++) {
        if (*place >= bytes->size || bytes->values[*place] != text->pieces[i]) {
            return 0;
        }
    }
    return 1;
}

static _Bool IsChallenge(const Text *challenge) {
    if (challenge == 0 || challenge->size != CHALLENGE_LETTERS) {
        return 0;
    }
    for (int i = 0; i < challenge->size; i++) {
        if (GetBase64Value(challenge->pieces[i]) < 0) {
            return 0;
        }
    }
    return 1;
}

/*
    Checks the kind of request, the challenge, the website's address, and that the
    page wasn't inside another website's page. Browsers have to write these first,
    in this order and without spaces, so this compares letters and needs no JSON
    reader. The standard describes this in section 5.8.1.2.
*/
static const char *CheckBrowserData(const PasskeyState *state, const char *type, const Text *challenge, const Bytes *browser) {
    if (state->address->size == 0) {
        return "The website's address isn't set";
    }
    if (!IsChallenge(challenge)) {
        return "The challenge isn't one of ours";
    }
    int place = 0;
    _Bool isExpected = TakeLetters(browser, &place, "{\"type\":\"") && TakeLetters(browser, &place, type)
        && TakeLetters(browser, &place, "\",\"challenge\":\"") && TakeText(browser, &place, challenge)
        && TakeLetters(browser, &place, "\",\"origin\":\"") && TakeText(browser, &place, state->address)
        && TakeLetters(browser, &place, "\",\"crossOrigin\":false");
    /* Then comes the end, or more entries, which browsers may add. */
    if (!isExpected || place >= browser->size || (browser->values[place] != '}' && browser->values[place] != ',')) {
        return WRONG_REQUEST;
    }
    return 0;
}

/* ---- What the device wrote ---- */

static void HashBytes(const unsigned char *first, int firstSize, const unsigned char *second, int secondSize, unsigned char *hash) {
    br_sha256_context context;
    br_sha256_init(&context);
    br_sha256_update(&context, first, firstSize);
    br_sha256_update(&context, second, secondSize);
    br_sha256_out(&context, hash);
}

/* Finds whether the device data starts with the hash of the website's name. */
static _Bool IsForSite(const Text *site, const Bytes *device) {
    br_sha256_context context;
    br_sha256_init(&context);
    for (int i = 0; i < site->size; i++) {
        /* FindSite only allows plain letters, which take one byte each. */
        unsigned char letter = (unsigned char) site->pieces[i];
        br_sha256_update(&context, &letter, 1);
    }
    unsigned char hash[HASH_SIZE];
    br_sha256_out(&context, hash);
    return memcmp(hash, device->values, HASH_SIZE) == 0;
}

/* Checks what new passkeys and sign-ins share. */
static const char *CheckDeviceData(const PasskeyState *state, const Bytes *device) {
    if (device->size < COUNTER_END) {
        return "The device data is too short";
    }
    if (!IsForSite(state->site, device)) {
        return "The passkey is for another website";
    }
    int flags = device->values[FLAGS_AT];
    if ((flags & PERSON_HERE) == 0) {
        return "No one approved it on the device";
    }
    if ((flags & PERSON_CHECKED) == 0) {
        return "The device didn't check who was there";
    }
    if ((flags & CAN_SYNC) == 0 && (flags & HAS_SYNCED) != 0) {
        return "The device says the passkey was copied, but that it can't be";
    }
    return 0;
}

/* Reads the counter. An integer can't hold the largest ones, so those are
   refused instead of being wrong. */
static const char *ReadCounter(const Bytes *device, int *counter) {
    uint32_t value = br_dec32be(device->values + COUNTER_AT);
    *counter = (int) value;
    return *counter < 0 ? "The counter is too large" : 0;
}

/* ---- Public keys ---- */

/* A public key's numbers: x and y after BOTH_NUMBERS_MARK, or a modulus. */
typedef struct {
    _Bool isCurve;
    unsigned char point[POINT_SIZE];
    unsigned char modulus[MODULUS_SIZE];
} PublicKey;

static _Bool HasBytesAt(const unsigned char *all, int size, int start, const unsigned char *expected, int expectedSize) {
    return size - start >= expectedSize && memcmp(all + start, expected, expectedSize) == 0;
}

/* Finds whether x and y are on the curve that ES256 uses. Its math is only safe
   for those. BearSSL checks that before it multiplies, and 1 is the simplest
   number to multiply by. */
static _Bool IsOnCurve(const unsigned char *point) {
    static const unsigned char one[] = {1};
    unsigned char result[POINT_SIZE];
    memcpy(result, point, POINT_SIZE);
    return br_ec_p256_m31.mul(result, POINT_SIZE, one, sizeof(one), BR_EC_secp256r1) != 0;
}

/* Reads the public key that a new passkey's device wrote. More can only come
   after it if the device said so. */
static const char *ReadDeviceKey(const unsigned char *key, int size, _Bool hasExtras, PublicKey *read) {
    int middleAt = sizeof(ES256_DEVICE_START) + CURVE_NUMBER_SIZE;
    int yAt = middleAt + sizeof(ES256_DEVICE_MIDDLE);
    int keySize = yAt + CURVE_NUMBER_SIZE;
    if (HasBytesAt(key, size, 0, ES256_DEVICE_START, sizeof(ES256_DEVICE_START))
            && HasBytesAt(key, size, middleAt, ES256_DEVICE_MIDDLE, sizeof(ES256_DEVICE_MIDDLE))) {
        if (size < keySize || (size > keySize && !hasExtras)) {
            return WRONG_KEY_SIZE;
        }
        read->isCurve = 1;
        read->point[0] = BOTH_NUMBERS_MARK;
        memcpy(read->point + 1, key + sizeof(ES256_DEVICE_START), CURVE_NUMBER_SIZE);
        memcpy(read->point + 1 + CURVE_NUMBER_SIZE, key + yAt, CURVE_NUMBER_SIZE);
        return IsOnCurve(read->point) ? 0 : UNREAL_KEY;
    }

    int endAt = sizeof(RS256_DEVICE_START) + MODULUS_SIZE;
    keySize = endAt + sizeof(RS256_DEVICE_END);
    if (HasBytesAt(key, size, 0, RS256_DEVICE_START, sizeof(RS256_DEVICE_START))
            && HasBytesAt(key, size, endAt, RS256_DEVICE_END, sizeof(RS256_DEVICE_END))) {
        if (size > keySize && !hasExtras) {
            return WRONG_KEY_SIZE;
        }
        read->isCurve = 0;
        memcpy(read->modulus, key + sizeof(RS256_DEVICE_START), MODULUS_SIZE);
        /* A real one uses its highest bit, or it would be weaker, and it's odd,
           since it's two large primes multiplied. */
        _Bool isFullSize = (read->modulus[0] & 0x80) != 0;
        _Bool isOdd = (read->modulus[MODULUS_SIZE - 1] & 1) != 0;
        return isFullSize && isOdd ? 0 : UNREAL_KEY;
    }
    return "The public key is a kind we don't accept";
}

/* Writes a public key as GetPublicKey gives it, which is the same text as on the
   bytecode target. */
static Text *WriteSavedKey(const PublicKey *key) {
    unsigned char bytes[sizeof(RS256_SAVED_START) + MODULUS_SIZE + sizeof(RS256_SAVED_END)];
    if (key->isCurve) {
        memcpy(bytes, ES256_SAVED_START, sizeof(ES256_SAVED_START));
        memcpy(bytes + sizeof(ES256_SAVED_START), key->point + 1, 2 * CURVE_NUMBER_SIZE);
        return WriteBase64(ES256_NAME, bytes, sizeof(ES256_SAVED_START) + 2 * CURVE_NUMBER_SIZE);
    }
    memcpy(bytes, RS256_SAVED_START, sizeof(RS256_SAVED_START));
    memcpy(bytes + sizeof(RS256_SAVED_START), key->modulus, MODULUS_SIZE);
    memcpy(bytes + sizeof(RS256_SAVED_START) + MODULUS_SIZE, RS256_SAVED_END, sizeof(RS256_SAVED_END));
    return WriteBase64(RS256_NAME, bytes, sizeof(bytes));
}

/* Reads a public key that WriteSavedKey wrote. No other form is accepted. */
static const char *ReadSavedKey(const Text *saved, PublicKey *read) {
    read->isCurve = HasLettersAt(saved, 0, ES256_NAME);
    if (!read->isCurve && !HasLettersAt(saved, 0, RS256_NAME)) {
        return "The saved public key is a kind we don't accept";
    }
    Bytes bytes;
    const char *problem = ReadBase64From(saved, KEY_NAME_SIZE, &bytes);
    if (problem != 0) {
        return problem;
    }
    if (read->isCurve) {
        if (bytes.size != sizeof(ES256_SAVED_START) + 2 * CURVE_NUMBER_SIZE
                || !HasBytesAt(bytes.values, bytes.size, 0, ES256_SAVED_START, sizeof(ES256_SAVED_START))) {
            return UNREADABLE;
        }
        memcpy(read->point, bytes.values + sizeof(ES256_SAVED_START) - 1, POINT_SIZE);
        return 0;
    }
    int endAt = sizeof(RS256_SAVED_START) + MODULUS_SIZE;
    if (bytes.size != endAt + (int) sizeof(RS256_SAVED_END)
            || !HasBytesAt(bytes.values, bytes.size, 0, RS256_SAVED_START, sizeof(RS256_SAVED_START))
            || !HasBytesAt(bytes.values, bytes.size, endAt, RS256_SAVED_END, sizeof(RS256_SAVED_END))) {
        return UNREADABLE;
    }
    memcpy(read->modulus, bytes.values + sizeof(RS256_SAVED_START), MODULUS_SIZE);
    return 0;
}

/* ---- Signatures ---- */

/* Moves past a mark and a size, and gives the size, or -1 if they're wrong or
   more than what is left. A size has to be written in the shortest way. */
static int TakeMarkAndSize(const Bytes *bytes, int *place, int mark) {
    if (bytes->size - *place < 2 || bytes->values[*place] != mark) {
        return -1;
    }
    int size = bytes->values[*place + 1];
    *place += 2;
    if (size >= SMALLEST_LONG_SIZE) {
        /* The size itself is in the next one or two bytes. */
        int count = size - SMALLEST_LONG_SIZE;
        if (count < 1 || count > 2 || bytes->size - *place < count) {
            return -1;
        }
        size = bytes->values[(*place)++];
        int smallest = SMALLEST_LONG_SIZE;
        if (count == 2) {
            size = size << 8 | bytes->values[(*place)++];
            smallest = 256;
        }
        if (size < smallest) {
            return -1;
        }
    }
    return size <= bytes->size - *place ? size : -1;
}

/* Moves past an integer. It can't be empty, or start with a zero that it doesn't
   need. */
static _Bool TakeInteger(const Bytes *bytes, int *place) {
    int size = TakeMarkAndSize(bytes, place, INTEGER_MARK);
    if (size < 1) {
        return 0;
    }
    const unsigned char *value = bytes->values + *place;
    *place += size;
    return size == 1 || value[0] != 0 || value[1] >= 0x80;
}

/* Finds whether an ES256 signature is exactly a list of two integers. BearSSL
   allows other ways of writing one, and the bytecode target doesn't. */
static _Bool IsCurveSignature(const Bytes *signature) {
    int place = 0;
    int size = TakeMarkAndSize(signature, &place, LIST_MARK);
    return size == signature->size - place && TakeInteger(signature, &place)
        && TakeInteger(signature, &place) && place == signature->size;
}

/* Checks that the loaded passkey's private key signed this. Devices sign the
   device data and then the hash of the browser data. */
static const char *CheckSignature(const PasskeyState *state, const Bytes *device, const Bytes *browser, const Text *signatureText) {
    Bytes signature;
    const char *problem = ReadBase64(signatureText, &signature);
    if (problem != 0) {
        return problem;
    }
    PublicKey key;
    problem = ReadSavedKey(state->publicKey, &key);
    if (problem != 0) {
        return problem;
    }

    unsigned char browserHash[HASH_SIZE];
    HashBytes(browser->values, browser->size, 0, 0, browserHash);
    unsigned char hash[HASH_SIZE];
    HashBytes(device->values, device->size, browserHash, HASH_SIZE, hash);

    _Bool isGood;
    if (key.isCurve) {
        if (!IsCurveSignature(&signature)) {
            return UNREADABLE;
        }
        br_ec_public_key curveKey = {BR_EC_secp256r1, key.point, POINT_SIZE};
        isGood = br_ecdsa_i31_vrfy_asn1(&br_ec_p256_m31, hash, HASH_SIZE, &curveKey, signature.values, signature.size) != 0;
    } else {
        if (signature.size != MODULUS_SIZE) {
            return UNREADABLE;
        }
        br_rsa_public_key modulusKey = {key.modulus, MODULUS_SIZE, (unsigned char *) RS256_EXPONENT, sizeof(RS256_EXPONENT)};
        unsigned char signedHash[HASH_SIZE];
        isGood = br_rsa_i31_pkcs1_vrfy(signature.values, signature.size, BR_HASH_OID_SHA256, HASH_SIZE, &modulusKey, signedHash) != 0
            && memcmp(signedHash, hash, HASH_SIZE) == 0;
    }
    return isGood ? 0 : "The signature is wrong";
}

/* ---- The two checks ---- */

static void LoadPasskey(PasskeyState *state, Text *identifier, Text *publicKey, int counter, _Bool canSync) {
    state->identifier = identifier;
    state->publicKey = publicKey;
    state->counter = counter;
    state->canSync = canSync;
}

/* Checks a new passkey, and keeps it if nothing is wrong. There's no signature to
   check yet. That comes with the first sign-in. */
static const char *CheckNew(PasskeyState *state, const Text *challenge, const Text *browserData, const Text *deviceData) {
    Bytes browser;
    const char *problem = ReadBase64(browserData, &browser);
    if (problem == 0) {
        problem = CheckBrowserData(state, "webauthn.create", challenge, &browser);
    }
    if (problem != 0) {
        return problem;
    }
    Bytes device;
    problem = ReadBase64(deviceData, &device);
    if (problem == 0) {
        problem = CheckDeviceData(state, &device);
    }
    if (problem != 0) {
        return problem;
    }
    int flags = device.values[FLAGS_AT];
    if ((flags & HAS_NEW_KEY) == 0 || device.size <= IDENTIFIER_AT) {
        return "There is no new passkey in it";
    }
    int size = device.values[IDENTIFIER_SIZE_AT] << 8 | device.values[IDENTIFIER_SIZE_AT + 1];
    int keyAt = IDENTIFIER_AT + size;
    if (size == 0 || size > LONGEST_IDENTIFIER || device.size <= keyAt) {
        return "The identifier's size is wrong";
    }
    PublicKey key;
    problem = ReadDeviceKey(device.values + keyAt, device.size - keyAt, (flags & HAS_EXTRAS) != 0, &key);
    int counter = 0;
    if (problem == 0) {
        problem = ReadCounter(&device, &counter);
    }
    if (problem != 0) {
        return problem;
    }
    Text *identifier = WriteBase64("", device.values + IDENTIFIER_AT, size);
    KEEP_REFERENCE(keptIdentifier, identifier);
    LoadPasskey(state, identifier, WriteSavedKey(&key), counter, (flags & CAN_SYNC) != 0);
    return 0;
}

/* Checks a sign-in with the loaded passkey, and keeps its new counter. */
static const char *CheckSignIn(PasskeyState *state, const Text *challenge, const Text *identifier, const Text *browserData, const Text *deviceData, const Text *signature) {
    /* If nothing was loaded, the identifier is empty. An empty one from the
       browser can't be allowed to match that. */
    if (state->identifier->size == 0 || identifier == 0 || Quorum_Compare_Text(state->identifier, identifier) != 0) {
        return "It is a different passkey from the one loaded";
    }
    Bytes browser;
    const char *problem = ReadBase64(browserData, &browser);
    if (problem == 0) {
        problem = CheckBrowserData(state, "webauthn.get", challenge, &browser);
    }
    if (problem != 0) {
        return problem;
    }
    Bytes device;
    problem = ReadBase64(deviceData, &device);
    if (problem == 0) {
        problem = CheckDeviceData(state, &device);
    }
    if (problem != 0) {
        return problem;
    }
    int flags = device.values[FLAGS_AT];
    if ((flags & (HAS_NEW_KEY | HAS_EXTRAS)) == 0 && device.size != COUNTER_END) {
        return "The device data is the wrong size";
    }
    if (((flags & CAN_SYNC) != 0) != state->canSync) {
        return "Whether the passkey can sync has changed";
    }
    problem = CheckSignature(state, &device, &browser, signature);
    int counter = 0;
    if (problem == 0) {
        problem = ReadCounter(&device, &counter);
    }
    if (problem != 0) {
        return problem;
    }
    /* A copy of a passkey counts separately, so sooner or later one repeats a
       number. Passkeys that don't count always say 0. */
    if (counter <= state->counter && (counter != 0 || state->counter != 0)) {
        return "The counter didn't go up, so there may be a copy of this passkey";
    }
    state->counter = counter;
    return 0;
}

/* Keeps why a check was refused, and gives whether it was accepted. */
static _Bool Finish(PasskeyState *state, const char *problem) {
    state->problem = problem == 0 ? "" : problem;
    return problem == 0;
}

/* ---- The system actions ---- */

/* If the address isn't one we accept, the old one is cleared, so that later checks
   can't use it by mistake. */
_Bool Libraries_Security_Passkey_SetAddress_text(void *me, ObjectData *data, Text *address, ErrorPlace *errorPlace) {
    PasskeyState *state = GetState(data);
    int start = 0;
    int end = 0;
    if (address == 0 || !FindSite(address, &start, &end)) {
        state->address = Quorum_Make_Text_Of_Size(0);
        state->site = state->address;
        return 0;
    }
    Text *site = Quorum_Make_Text_Of_Size(end - start);
    memcpy(site->pieces, address->pieces + start, (end - start) * sizeof(address->pieces[0]));
    state->address = address;
    state->site = site;
    return 1;
}

Text *Libraries_Security_Passkey_GetSite(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetState(data)->site;
}

Text *Libraries_Security_Passkey_GenerateChallenge(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    static const char message[] = "I could not get safe random numbers from this computer.";
    unsigned char bytes[CHALLENGE_BYTES];
    if (!FillWithRandom(bytes, CHALLENGE_BYTES)) {
        errorPlace->kind = PLAIN_ERROR;
        errorPlace->message = Quorum_Make_Text_From(message, sizeof(message) - 1);
        return 0;
    }
    return WriteBase64("", bytes, CHALLENGE_BYTES);
}

void Libraries_Security_Passkey_Load_text_text_integer_boolean(void *me, ObjectData *data, Text *identifier, Text *publicKey, int counter, _Bool canSync, ErrorPlace *errorPlace) {
    PasskeyState *state = GetState(data);
    Text *empty = Quorum_Make_Text_Of_Size(0);
    LoadPasskey(state, identifier == 0 ? empty : identifier, publicKey == 0 ? empty : publicKey, counter, canSync);
}

_Bool Libraries_Security_Passkey_CheckNew_text_text_text(void *me, ObjectData *data, Text *challenge, Text *browserData, Text *deviceData, ErrorPlace *errorPlace) {
    PasskeyState *state = GetState(data);
    /* If this one is refused, nothing may be left that could be saved. */
    Text *empty = Quorum_Make_Text_Of_Size(0);
    LoadPasskey(state, empty, empty, 0, 0);
    return Finish(state, CheckNew(state, challenge, browserData, deviceData));
}

_Bool Libraries_Security_Passkey_CheckSignIn_text_text_text_text_text(void *me, ObjectData *data, Text *challenge, Text *identifier, Text *browserData, Text *deviceData, Text *signature, ErrorPlace *errorPlace) {
    PasskeyState *state = GetState(data);
    return Finish(state, CheckSignIn(state, challenge, identifier, browserData, deviceData, signature));
}

Text *Libraries_Security_Passkey_GetIdentifier(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetState(data)->identifier;
}

Text *Libraries_Security_Passkey_GetPublicKey(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetState(data)->publicKey;
}

int Libraries_Security_Passkey_GetCounter(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetState(data)->counter;
}

_Bool Libraries_Security_Passkey_CanSync(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetState(data)->canSync;
}

Text *Libraries_Security_Passkey_GetProblem(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const char *problem = GetState(data)->problem;
    return Quorum_Make_Text_From(problem, (int) __builtin_strlen(problem));
}

#include "BearSSL/AllFiles.c"
