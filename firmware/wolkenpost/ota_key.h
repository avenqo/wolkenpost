// Wolkenpost – public key for signed firmware updates (ECDSA P-256).
// The private key is NOT in the repository (see docs/ota.md, "Signing key"). A firmware image is accepted
// over the air only if it was signed with the matching private key.
#pragma once
#include <stddef.h>

static const char OTA_PUBLIC_KEY[] =
  "-----BEGIN PUBLIC KEY-----\n"
  "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEb+OsLNBzgqp7cppsRBwCCM8oQ3G9\n"
  "Tv48j3QwqeRAwJ2WAHFhxIst5N5iRHmFcUr+Cq1dfmYmk5gzzDW8qH+qxA==\n"
  "-----END PUBLIC KEY-----\n"
  ;
static const size_t OTA_PUBLIC_KEY_LEN = sizeof OTA_PUBLIC_KEY;   // including the terminating 0, as mbedTLS wants for PEM
