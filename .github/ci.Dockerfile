## @file ci.Dockerfile
# @brief Prepare the Linux toolchain for offline C++ builds and validation.
# @author Watson
FROM ubuntu:26.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      cmake ninja-build g++ clang python3 \
    && rm -rf /var/lib/apt/lists/*
