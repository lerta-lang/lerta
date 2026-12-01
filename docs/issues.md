# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## A file on a network share gets a URI of four slashes (*unverified*)

- Where: `uri_of_path` in `compiler/lsp/uri.lerta` writes the root of `\\server\share\` into the URI's path, and `path_of_uri` reads a host other than `localhost` as no file.
- How to see it: references in a file whose real path is on a share, as one of a mapped drive may be, give `file:////server/share/a.lerta`, where `file://server/share/a.lerta` is meant.
- How to fix it: write a share as the URI's host, and read a host as a share on Windows.
