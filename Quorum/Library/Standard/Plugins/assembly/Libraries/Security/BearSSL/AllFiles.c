/*
    Every BearSSL file that Passkey needs, as one, because each library class has
    one C file. Passkey.c includes this at its end.
*/
#include "inner.h"

#include "ccopy.c"
#include "dec32be.c"
#include "ec_p256_m31.c"
/* ec_p256_m31.c has its own variables with these names. */
#define P256_N CURVE_ORDER
#define P256_G CURVE_START
#include "ec_secp256r1.c"
#undef P256_N
#undef P256_G
#include "ec_secp384r1.c"
#include "ec_secp521r1.c"
#include "ecdsa_atr.c"
#include "ecdsa_i31_bits.c"
#include "ecdsa_i31_vrfy_asn1.c"
#include "ecdsa_i31_vrfy_raw.c"
#include "enc32be.c"
#include "i31_add.c"
#include "i31_bitlen.c"
#include "i31_decmod.c"
#include "i31_decode.c"
#include "i31_encode.c"
#include "i31_fmont.c"
#include "i31_iszero.c"
#include "i31_modpow.c"
#include "i31_modpow2.c"
#include "i31_montmul.c"
#include "i31_muladd.c"
#include "i31_ninv31.c"
#include "i31_rshift.c"
#include "i31_sub.c"
#include "i31_tmont.c"
#include "i32_div32.c"
#include "rsa_i31_pkcs1_vrfy.c"
#include "rsa_i31_pub.c"
#include "rsa_pkcs1_sig_unpad.c"
#include "sha2small.c"
