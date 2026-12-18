# Sandbox for fastb64Bee: compile, test and measure the code of contributions, with no network and no secret.
# Built once on the volunteer's machine, with network, by the local bee's launcher (never by hand).
#
# Base image: ubuntu 24.04, pinned by its digest, the same as the judge's common image (tools/judge/Dockerfile.base
# of the hive): same system, same compiler.
FROM mirror.gcr.io/library/ubuntu@sha256:24737cef17f4e22b1977df7d9a05e77c4e28b7da5b8911f8d8ccda136bf3573c

ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
 && apt-get install -y --no-install-recommends build-essential make binutils valgrind python3 \
 && rm -rf /var/lib/apt/lists/*

# An unprivileged user. UID 1000 is the first user of most Linux workstations, so that the files made in the
# work tree stay readable outside the container.
RUN userdel -r ubuntu 2>/dev/null || true \
 && useradd --create-home --uid 1000 --shell /bin/bash bee
USER bee
ENV CC=gcc PYTHONDONTWRITEBYTECODE=1
WORKDIR /travail
CMD ["bash"]
