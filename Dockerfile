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

# Install elan and the target Lean 4 toolchain
RUN curl -sSf https://raw.githubusercontent.com/leanprover/elan/master/elan-init.sh \
    | sh -s -- -y --default-toolchain "${LEAN_TOOLCHAIN}"

ENV PATH="/root/.elan/bin:${PATH}"

WORKDIR /opt/tarski
COPY . /opt/tarski

# Build release binary and run the full C17 unit test suite during image build
RUN make clean && make release

# Mount point for external Lean 4 repositories audited via CLI or Studio
RUN mkdir -p /workspace
VOLUME ["/workspace"]

EXPOSE 8080

ENTRYPOINT ["/opt/tarski/tarski"]
CMD ["serve", "--port", "8080"]