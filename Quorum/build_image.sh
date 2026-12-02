#!/bin/sh
# Builds the Quorum compile server image for both platforms and pushes it to
# Docker Hub. Change the version below before each release.
set -e

version=14.5.0

builder=quorum_builder
docker buildx use "$builder" 2>/dev/null ||
    docker buildx create --name "$builder" --node "${builder}0" --use

docker buildx build --no-cache --pull \
    -f Dockerfile.quorum.build \
    -t andreasstefik/quorum:"$version" \
    --platform linux/amd64,linux/arm64 --push .

# The builder keeps its own cache; clear it so it doesn't build up.
docker buildx prune --builder "$builder" -f
