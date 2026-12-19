# Headless C&C Generals: Zero Hour Dedicated Server (Debian Bookworm amd64 + Wine32 + Node.js Manager)
# Runs generalszh.exe -dedicated completely headless (zero GPU, zero X11, zero audio, zero Steam/original game install).
FROM --platform=linux/amd64 debian:bookworm-slim

ENV DEBIAN_FRONTEND=noninteractive

RUN dpkg --add-architecture i386 \
    && apt-get update \
    && apt-get install -y --no-install-recommends \
        ca-certificates \
        curl \
        nodejs \
        wine \
        wine32:i386 \
    && rm -rf /var/lib/apt/lists/*

# Run as unprivileged user for VDS security
RUN useradd -m -u 1000 -s /bin/bash zh \
    && mkdir -p /srv/zh/app /srv/zh/bin /srv/zh/data /srv/zh/mods /srv/zh/logs /srv/zh/wineprefix \
    && chown -R zh:zh /srv/zh

USER zh
WORKDIR /srv/zh/app

ENV HOME=/home/zh \
    WINEARCH=win32 \
    WINEPREFIX=/srv/zh/wineprefix \
    WINEDEBUG=-all \
    WINEDLLOVERRIDES="msvcp140,msvcp140_1,msvcp140_2,msvcp140_atomic_wait,msvcp140_codecvt_ids,vcruntime140,vcruntime140_threads,concrt140=n,b;mscoree,mshtml=" \
    DISPLAY= \
    ZH_BIN_DIR=/srv/zh/bin \
    ZH_DATA_DIR=/srv/zh/data \
    ZH_MODS_DIR=/srv/zh/mods \
    ZH_LOGS_DIR=/srv/zh/logs \
    GAME_PORT=8088 \
    STATUS_PORT=8088

# Pre-initialize the 32-bit Wine prefix at image build time so container startup is instant
RUN wineboot --init && wineserver -w || true

COPY --chown=zh:zh manager.js /srv/zh/app/manager.js

EXPOSE 8088/udp 8088/tcp

HEALTHCHECK --interval=15s --timeout=3s --start-period=10s --retries=3 \
    CMD curl -fsS "http://127.0.0.1:${STATUS_PORT:-8088}/health" || exit 1

CMD ["node", "/srv/zh/app/manager.js"]
