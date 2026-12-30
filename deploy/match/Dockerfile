# syntax=docker/dockerfile:1
# Build from the repository root. Only the export and server runtime ship.
FROM emscripten/emsdk:7.0.0@sha256:6bd7aef93408b10bf7b36642cb7c91119b302f720b9ec2d20439f73cf07fe894 AS build
WORKDIR /build
COPY . .
RUN python3 -B -m services.match.build /engine

FROM node:22-alpine
WORKDIR /app
COPY --from=build /engine/engine.cjs /engine/engine.wasm ./services/match/
COPY apps/player/director.js apps/player/telemetry.js apps/player/netcode.js apps/player/outfit.js ./apps/player/
COPY assets/manifests/rosters.json ./assets/manifests/
COPY services/match/*.cjs ./services/match/
COPY web/transport/vendor/ws-8.21.0 ./web/transport/vendor/ws-8.21.0/
ENV PORT=8081
USER 10001:10001
EXPOSE 8081
CMD ["node","services/match/server.cjs"]
