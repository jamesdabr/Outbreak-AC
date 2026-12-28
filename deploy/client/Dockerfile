# syntax=docker/dockerfile:1
# Use the repository root as context. See Dockerfile.dockerignore.
FROM emscripten/emsdk:7.0.0@sha256:6bd7aef93408b10bf7b36642cb7c91119b302f720b9ec2d20439f73cf07fe894 AS build
WORKDIR /build
COPY . .
ARG SOURCE_REVISION
RUN OUTBREAK_REVISION="$SOURCE_REVISION" bash deploy/build-client.sh /site

FROM caddy:2-alpine@sha256:003a97808e781aa9f7e75cc2f43d34d461099031faf5e20faefb9f61126836f0
COPY deploy/client/Caddyfile /etc/caddy/Caddyfile
COPY --from=build /site/ /srv/
ENV PORT=10000 XDG_CONFIG_HOME=/tmp/config XDG_DATA_HOME=/tmp/data
USER 10001:10001
EXPOSE 10000
CMD ["caddy", "run", "--config", "/etc/caddy/Caddyfile", "--adapter", "caddyfile"]
