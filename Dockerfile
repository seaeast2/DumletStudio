FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends \
    libc6-i386 lib32stdc++6 lib32z1 libarchive-tools binutils make file \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /work
CMD ["bash","-c","bash probe.sh && bash setup.sh"]
