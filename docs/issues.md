# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## TLS sends an IP address as the server's name

`lerta_tls_session` of `runtime/tls.c` gives Mbed TLS the host as it is, which it sends as SNI even for an IP address, which RFC 6066 forbids; a strict server may refuse it. `fetch('https://127.0.0.1:8443/')` sends `127.0.0.1` as the server's name, where curl sends none. Fix: leave SNI out for an IP address, as Go and curl do, by giving Mbed TLS no host (`mbedtls_ssl_set_hostname(ssl, NULL)`), which then checks no name either; and check that the server's certificate names the address among its subject alternative names (`mbedtls_x509_parse_subject_alt_name`), in a verify callback of the session.
