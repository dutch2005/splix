FROM debian:trixie-slim

# Debian 13 supplies GCC 14. The CI toolchains cross-build from amd64.
ARG DEB_ARCH=amd64
RUN set -eu; \
    case "$DEB_ARCH" in \
        amd64)   compiler="" ;; \
        arm64)   compiler=g++-aarch64-linux-gnu ;; \
        armhf)   compiler=g++-arm-linux-gnueabihf ;; \
        i386)    compiler=g++-i686-linux-gnu ;; \
        riscv64) compiler=g++-riscv64-linux-gnu ;; \
        *) echo "Unsupported Debian architecture $DEB_ARCH" >&2; exit 2 ;; \
    esac; \
    if [ "$DEB_ARCH" != amd64 ]; then dpkg --add-architecture "$DEB_ARCH"; fi; \
    apt-get update; \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        build-essential cmake pkg-config file $compiler \
        "libpappl-dev:$DEB_ARCH" "libcups2-dev:$DEB_ARCH" "libjbig-dev:$DEB_ARCH" \
        python3 cups-ipp-utils libgtest-dev; \
    rm -rf /var/lib/apt/lists/*

WORKDIR /workspace
CMD ["bash"]
