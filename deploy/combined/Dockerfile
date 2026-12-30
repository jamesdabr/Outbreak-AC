# syntax=docker/dockerfile:1
# Build from the repository root. Only the export and server runtime ship.
FROM emscripten/emsdk:7.0.0@sha256:6bd7aef93408b10bf7b36642cb7c91119b302f720b9ec2d20439f73cf07fe894 AS build
WORKDIR /build
COPY . .
ARG SOURCE_REVISION
RUN OUTBREAK_REVISION="$SOURCE_REVISION" OUTBREAK_ENGINE_OUT=/engine bash deploy/build-client.sh /site

FROM caddy:2-alpine@sha256:003a97808e781aa9f7e75cc2f43d34d461099031faf5e20faefb9f61126836f0 AS proxy
FROM node:22-alpine
WORKDIR /app
COPY --from=proxy /usr/bin/caddy /usr/bin/caddy
COPY --from=build /site/ /srv/
COPY --from=build /engine/engine.cjs /engine/engine.wasm ./services/match/
COPY apps/player/director.js apps/player/telemetry.js apps/player/netcode.js apps/player/outfit.js ./apps/player/
COPY assets/manifests/rosters.json ./assets/manifests/
COPY deploy/client/Caddyfile ./deploy/client/
COPY deploy/combined/start.cjs ./deploy/combined/
COPY services/match/*.cjs ./services/match/
COPY web/transport/vendor/ws-8.21.0 ./web/transport/vendor/ws-8.21.0/
ENV PORT=10000 XDG_CONFIG_HOME=/tmp/config XDG_DATA_HOME=/tmp/data
USER 10001:10001
EXPOSE 10000
HEALTHCHECK --interval=10s --timeout=3s --start-period=3s --retries=3 \
    CMD wget -qO- "http://127.0.0.1:${PORT}/healthz" || exit 1
CMD ["node","deploy/combined/start.cjs"]
