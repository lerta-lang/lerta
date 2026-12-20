# Alpine Linux, of musl, for the build and the tests of linux-musl-<arch>, of Docker's own
# architecture: make, curl, which fetches the seed, xz, which unpacks it and the compiler's LLVM,
# clang for the generated code and the runtime with GCC's files that it links with, Linux's
# headers, which libuv includes, script(1), which some tests run a terminal with, the certificates
# that the system trusts, which TLS reads, and the zones that the system holds, which std:time
# reads by name. The image is pinned as the CI's actions are.
FROM alpine@sha256:69447917796609cfd4bc55d0e4989e311549510ca3c5ee4eb768e25dce5f78bc
RUN apk add --no-cache bash build-base ca-certificates clang curl git linux-headers lld llvm make \
  tar tzdata util-linux-misc xz
