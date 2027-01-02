/*
    The system actions of Libraries.Network.NetworkExchange that don't need a
    server. CryptographicHash works out each hash.
*/
#include "../System/OpenFile.h"
#include "../System/GrowingBlock.h"
#include "../Containers/MakeByteArray.h"
#include "Libraries/Security/CryptographicHash.h"

typedef struct {
    const char *name;
    void *(*hash)(void *, void *, ErrorPlace *);
} NamedHash;

/* The bytecode target accepts all of these names too. */
static const NamedHash HASHES[] = {
    {"md5", Call_Libraries_Security_CryptographicHash_MessageDigest5},
    {"sha", Call_Libraries_Security_CryptographicHash_SecureHash1},
    {"sha1", Call_Libraries_Security_CryptographicHash_SecureHash1},
    {"sha-1", Call_Libraries_Security_CryptographicHash_SecureHash1},
    {"sha256", Call_Libraries_Security_CryptographicHash_SecureHash256},
    {"sha-256", Call_Libraries_Security_CryptographicHash_SecureHash256},
    {"sha384", Call_Libraries_Security_CryptographicHash_SecureHash384},
    {"sha-384", Call_Libraries_Security_CryptographicHash_SecureHash384},
    {"sha512", Call_Libraries_Security_CryptographicHash_SecureHash512},
    {"sha-512", Call_Libraries_Security_CryptographicHash_SecureHash512}
};
#define HASH_COUNT ((int) (sizeof(HASHES) / sizeof(HASHES[0])))

static const NamedHash *FindHash(const Text *name) {
    for (int i = 0; i < HASH_COUNT; i++) {
        if (MatchesLetters(name, HASHES[i].name)) {
            return &HASHES[i];
        }
    }
    return 0;
}

Text *Libraries_Network_NetworkExchange_HashString_text_text(void *me, ObjectData *data, Text *algorithm, Text *value, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(algorithm, errorPlace) || Quorum_Is_Undefined(value, errorPlace)) {
        return 0;
    }
    const NamedHash *found = FindHash(algorithm);
    if (found == 0) {
        errorPlace->message = FillInText("I do not know a hash named %.", algorithm, 0, 0);
        errorPlace->kind = PLAIN_ERROR;
        return 0;
    }
    void *bytes = EncodeToByteArray(value, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptBytes, bytes);
    void *hasher = New_Libraries_Security_CryptographicHash(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptHasher, hasher);
    void *hash = found->hash(hasher, bytes, errorPlace);
    return errorPlace->kind != NO_ERROR ? 0 : WriteHexadecimal(hash, SMALL_HEXADECIMAL_DIGITS);
}
