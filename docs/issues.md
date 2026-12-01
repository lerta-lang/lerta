# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## A file on a network share gets a URI of four slashes (*unverified*)

- Where: `uri_of_path` in `compiler/lsp/uri.lerta` writes the root of `\\server\share\` into the URI's path, and `path_of_uri` reads a host other than `localhost` as no file.
- How to see it: references in a file whose real path is on a share, as one of a mapped drive may be, give `file:////server/share/a.lerta`, where `file://server/share/a.lerta` is meant.
- How to fix it: write a share as the URI's host, and read a host as a share on Windows.

## A heading's anchor drops the combining marks

- Where: `slug` in `site/markdown.lerta` keeps the letters and numbers of a heading, and `_`, but not its combining marks (general category M) nor its connector punctuation (Pc) but `_`, which GitHub keeps too, as std tells no class of them.
- How to see it: `# Cafe\u{301}`, with U+0301 after the `e`, gets the anchor `cafe`, where GitHub gives `cafe\u{301}`, so that a link written for GitHub does not reach the heading on the site.
- How to fix it: keep the marks and the connector punctuation, once std tells them.
