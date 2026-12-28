# Build with the repository root as context. See Dockerfile.dockerignore.
FROM ubuntu:24.04@sha256:541f4bc68ba6724c7bbf055e3f8e9fd1be134f690a5521a22e7904249ed82f09 AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ make zlib1g-dev \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /build
COPY source/enet/ source/enet/
# Use the bundled configure script even if checkout timestamps differ.
RUN cd source/enet && ./configure --disable-maintainer-mode --disable-shared --enable-static && make
COPY source/src/ source/src/
RUN make -C source/src CXX=g++ server && strip source/src/ac_server

# Private native process only. No public HTTP listener or exposed UDP port.
FROM ubuntu:24.04@sha256:541f4bc68ba6724c7bbf055e3f8e9fd1be134f690a5521a22e7904249ed82f09
RUN apt-get update && apt-get install -y --no-install-recommends libstdc++6 zlib1g \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /opt/outbreak
COPY --from=build /build/source/src/ac_server ./
COPY source/README.txt source/README_CUBEENGINE.txt source/enet/LICENSE ./notices/
COPY packages/maps/official/ac_desert.cgz packages/maps/official/official_readme.txt ./packages/maps/official/
COPY config/outbreak-teams-server.cfg deploy/server/maprot.cfg ./config/
COPY deploy/server/start-server.sh ./
RUN mkdir logs demo private && chmod 700 private && chown 10001:10001 logs demo config private
USER 10001:10001
STOPSIGNAL SIGINT
ENTRYPOINT ["/bin/sh", "./start-server.sh"]
