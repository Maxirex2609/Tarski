FROM ubuntu:24.04

ARG DEBIAN_FRONTEND=noninteractive
ARG LEAN_TOOLCHAIN=leanprover/lean4:v4.36.0-rc1

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    curl \
    gcc \
    git \
    make \
    python3 \
    xz-utils \
    && rm -rf /var/lib/apt/lists/*

# Install elan and the target Lean 4 toolchain (includes lake + leanchecker)
RUN curl -sSf https://raw.githubusercontent.com/leanprover/elan/master/elan-init.sh \
    | sh -s -- -y --default-toolchain "${LEAN_TOOLCHAIN}"

ENV PATH="/root/.elan/bin:/usr/local/bin:${PATH}"

# Build and install lean4export matching the container's Lean 4 toolchain
RUN git clone --depth 1 https://github.com/leanprover/lean4export.git /tmp/lean4export \
    && cd /tmp/lean4export \
    && echo "${LEAN_TOOLCHAIN}" > lean-toolchain \
    && lake build \
    && cp .lake/build/bin/lean4export /usr/local/bin/lean4export \
    && chmod +x /usr/local/bin/lean4export \
    && rm -rf /tmp/lean4export

WORKDIR /opt/tarski
COPY . /opt/tarski

# Build release binary and run the full C17 unit test suite during image build
RUN make clean && make release

RUN mkdir -p /workspace
VOLUME ["/workspace"]

EXPOSE 8080

ENTRYPOINT ["/opt/tarski/tarski"]
CMD ["serve", "--port", "8080"]