# CookieCorp - single-container challenge (Express web app + in-process Puppeteer inspector bot)
FROM node:20-bookworm-slim

# System libraries required by the Chromium that Puppeteer drives.
RUN apt-get update && apt-get install -y --no-install-recommends \
      ca-certificates fonts-liberation dumb-init \
      libasound2 libatk-bridge2.0-0 libatk1.0-0 libc6 libcairo2 libcups2 \
      libdbus-1-3 libdrm2 libexpat1 libgbm1 libglib2.0-0 libgtk-3-0 \
      libnspr4 libnss3 libpango-1.0-0 libx11-6 libxcb1 libxcomposite1 \
      libxdamage1 libxext6 libxfixes3 libxkbcommon0 libxrandr2 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

# Install deps and let Puppeteer download its pinned Chromium (a fixed Chromium
# build keeps the cookie-eviction behaviour deterministic for this challenge).
ENV PUPPETEER_CACHE_DIR=/app/.puppeteer
COPY src/package*.json ./
RUN npm install --omit=dev

# App source + flag
COPY src/ ./
COPY flag.txt /flag.txt

ENV NODE_ENV=production \
    PORT=3000 \
    BOT_BASE_URL=http://127.0.0.1:3000

EXPOSE 3000

# Run unprivileged.
RUN useradd -m appuser && chown -R appuser:appuser /app
USER appuser

# dumb-init reaps zombie Chromium processes.
ENTRYPOINT ["dumb-init", "--"]
CMD ["node", "server.js"]
