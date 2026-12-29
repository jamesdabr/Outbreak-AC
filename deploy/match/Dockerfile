# syntax=docker/dockerfile:1
FROM python:3.12-alpine AS geometry
WORKDIR /build
COPY tools/content/checkpoint.py tools/content/checkpoint.py
COPY services/match/arena.py services/match/arena.py
RUN python -B -m services.match.arena /arena.json

FROM node:22-alpine
WORKDIR /app
COPY --from=geometry /arena.json /app/arena.json
COPY services/match/*.cjs ./services/match/
COPY web/transport/vendor/ws-8.21.0 ./web/transport/vendor/ws-8.21.0/
ENV PORT=8081
USER 10001:10001
EXPOSE 8081
CMD ["node","services/match/server.cjs"]
