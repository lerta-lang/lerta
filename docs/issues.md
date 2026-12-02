# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## TLS on Windows trusts only the roots it has

`lerta_os_root_certificates` of `runtime/platform_windows.c` gives the certificates of the store of trusted roots as they are. Windows keeps few there and fetches the others as a chain is checked through `CertGetCertificateChain`, so a server whose root Windows has not fetched yet, as on a fresh install, fails with `the certificate is not signed by a trusted authority`, where Edge and Go connect. *Unverified.* Fix: on Windows, check a chain that Mbed TLS does not trust through `CertGetCertificateChain`, in a verify callback of Mbed TLS.

## TLS sends an IP address as the server's name

`lerta_tls_session` of `runtime/tls.c` gives Mbed TLS the host as it is, which it sends as SNI even for an IP address, which RFC 6066 forbids; a strict server may refuse it. *Unverified.* Fix: leave SNI out for an IP address, as Go and curl do, which Mbed TLS 4.1 cannot without the host it verifies the certificate against: a change to its `ssl_write_hostname_ext`, or a newer version that leaves it out.


## serve_files of a drive-relative root on Windows

`serve_files('C:')` of `std/internal/http_files.lerta` serves the current directory of the drive at `/`, as `real_path` and `stat` take the root as it is, but `C:\a.txt` at `/a.txt`, as `below` joins the names after a `/`: with `outside_links`, a file from another directory than the root's; without it, 404 for each file. *Unverified.* Fix: resolve the root once as `serve_files` starts, or refuse a drive-relative one.

## add_day and add_month keep the offset across summer time

`add_day` and `add_month` of `DateTime` in `std/time.lerta` keep the offset, so that `DateTime.local()` in July, a day of New York's summer time, moved to January by `add_month(-6)` is written at `-04:00`, a time of day that New York's January does not have; `start_of_day` and `start_of_month` take the date in local time again, but the time of day is lost. Fix: decide whether a `DateTime` of local time keeps that it is local, so that these give the offset of the new date, or add a method that takes its date and time of day in local time again.

## std:args reads no required field of a type that converts itself

`find_defaults` of `std/internal/args_fields.lerta` reads the struct with a stand-in for each required field, an empty `String` for a `DateTime`, which `from_codable` refuses, so that `decode_args<{ at: DateTime }>` throws `std:args: at is required, of a type that converts itself`; an optional one, or one with a default, is read. Fix: let the probe skip a field whose stand-in its type refuses, and find the defaults of the others without it.
