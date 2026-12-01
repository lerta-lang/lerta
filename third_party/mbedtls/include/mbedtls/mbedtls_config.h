/**
 * \file mbedtls_config.h
 *
 * \brief Configuration options (set of defines)
 *
 *  Lerta's, in place of the one that Mbed TLS comes with: TLS 1.2 and 1.3 over streams, as client
 *  and server, with X.509 certificates, and what TLS needs alone. Its sources whose features this
 *  leaves out are left out of third_party/mbedtls.
 */
/*
 *  Copyright The Mbed TLS Contributors
 *  SPDX-License-Identifier: Apache-2.0 OR GPL-2.0-or-later
 */

#define MBEDTLS_CONFIG_VERSION 0x04000000

/* The texts of the errors that the runtime's failures give. */
#define MBEDTLS_ERROR_C

#define MBEDTLS_SSL_TLS_C
#define MBEDTLS_SSL_CLI_C
#define MBEDTLS_SSL_SRV_C
#define MBEDTLS_SSL_PROTO_TLS1_2
#define MBEDTLS_SSL_PROTO_TLS1_3

/* TLS 1.2 by ephemeral ECDH alone, signed by ECDSA or RSA; TLS 1.3 by ephemeral keys alone, as no
 * pre-shared keys or tickets are kept. */
#define MBEDTLS_KEY_EXCHANGE_ECDHE_ECDSA_ENABLED
#define MBEDTLS_KEY_EXCHANGE_ECDHE_RSA_ENABLED
#define MBEDTLS_SSL_TLS1_3_KEY_EXCHANGE_MODE_EPHEMERAL_ENABLED

/* So that middleboxes that know TLS 1.2 alone let TLS 1.3 through. */
#define MBEDTLS_SSL_TLS1_3_COMPATIBILITY_MODE

#define MBEDTLS_SSL_EXTENDED_MASTER_SECRET
#define MBEDTLS_SSL_SERVER_NAME_INDICATION

/* TLS 1.3 needs it. */
#define MBEDTLS_SSL_KEEP_PEER_CERTIFICATE

#define MBEDTLS_X509_USE_C
#define MBEDTLS_X509_CRT_PARSE_C
#define MBEDTLS_X509_RSASSA_PSS_SUPPORT
