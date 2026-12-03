# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## TLS on Windows trusts only the roots it has

`lerta_os_root_certificates` of `runtime/platform_windows.c` gives the certificates of the store of trusted roots as they are. Windows keeps few there and fetches the others as a chain is checked through `CertGetCertificateChain`, so a server whose root Windows has not fetched yet, as on a fresh install, fails with `the certificate is not signed by a trusted authority`, where Edge and Go connect: on a fresh Windows 11, which kept 23 roots, `fetch` failed so for `https://example.com/`, `https://github.com/` and `https://www.amazon.com/`, and connected once Windows had fetched the root of a server for PowerShell. Fix: on Windows, check a chain that Mbed TLS does not trust through `CertGetCertificateChain`, in a verify callback of Mbed TLS.

## TLS sends an IP address as the server's name

`lerta_tls_session` of `runtime/tls.c` gives Mbed TLS the host as it is, which it sends as SNI even for an IP address, which RFC 6066 forbids; a strict server may refuse it. `fetch('https://127.0.0.1:8443/')` sends `127.0.0.1` as the server's name, where curl sends none. Fix: leave SNI out for an IP address, as Go and curl do, by giving Mbed TLS no host (`mbedtls_ssl_set_hostname(ssl, NULL)`), which then checks no name either; and check that the server's certificate names the address among its subject alternative names (`mbedtls_x509_parse_subject_alt_name`), in a verify callback of the session.

## serve_files of a drive-relative root on Windows

`serve_files('C:')` of `std/internal/http_files.lerta` serves the current directory of the drive at `/`, as `real_path` and `stat` take the root as it is, but `C:\a.txt` at `/a.txt`, as `below` joins the names after a `/`: with `outside_links`, a file from another directory than the root's; without it, 404 for each file, as on Windows 11 for a file in the current directory, while `/Windows/win.ini` with `outside_links` gave `C:\Windows\win.ini`. Fix: resolve the root once as `serve_files` starts, or refuse a drive-relative one.
