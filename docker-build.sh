#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
docker build --platform linux/amd64 -t caanoo-sdk:local - < Dockerfile
docker run --rm --platform linux/amd64 --network none --user "$(id -u):$(id -g)" \
  -v "$PWD:/work" -v "$PWD/warehouse:/work/warehouse:ro" caanoo-sdk:local
