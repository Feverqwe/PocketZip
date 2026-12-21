/* SPDX-License-Identifier: GPL-2.0-only */
/* Immutable explicit archive trust, isolated from host/kernel key stores. */
#ifndef POCKETZIP_ASYMMETRIC_TRUST_H
#define POCKETZIP_ASYMMETRIC_TRUST_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
struct pocketzip_asymmetric_trust;
enum pocketzip_certificate_encoding { POCKETZIP_CERTIFICATE_DER, POCKETZIP_CERTIFICATE_HEX };
struct pocketzip_certificate {
    const void *data;
    size_t size;
    enum pocketzip_certificate_encoding encoding;
};
/* Copies all DER or ASCII hexadecimal inputs. On failure no partially configured trust
 * escapes. The immutable result can be borrowed by concurrent verifications;
 * its owner must retain it until those synchronous calls finish. */
int pocketzip_asymmetric_trust_create(const struct pocketzip_certificate *, size_t,
                                     struct pocketzip_asymmetric_trust **);
void pocketzip_asymmetric_trust_destroy(struct pocketzip_asymmetric_trust *);
size_t pocketzip_asymmetric_trust_count(const struct pocketzip_asymmetric_trust *);
/* Verifies detached PKCS#7 data and its chain against this object's anchors. */
int pocketzip_asymmetric_trust_verify(const struct pocketzip_asymmetric_trust *, const void *, size_t,
                                     const void *, size_t);
#ifdef __cplusplus
}
#endif
#endif
